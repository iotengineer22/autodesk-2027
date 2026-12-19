/*
 * Seeed XIAO nRF54L15 Sense + XIAO Round Display (GC9A01 240x240)
 * Proposal 1 + Proposal A:
 *  - Horizontal Oval Bubble (Fluid Physics & Inertia)
 *  - Vial Calibration Index Lines (|  |) with generous lock-on threshold
 *  - 360-Degree Full Perimeter Audio VU Ring
 *  - High-Contrast Camera-Ready UI
 *  - BLE GATT Server (Proposal A): Streams Roll, Pitch, Sound Level via Notify
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/audio/dmic.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <lvgl.h>
#include <stdio.h>
#include <math.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(bullseye_app, LOG_LEVEL_INF);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

/* Backlight GPIO */
#define HAS_BACKLIGHT DT_NODE_EXISTS(DT_ALIAS(backlight))
#if HAS_BACKLIGHT
static const struct gpio_dt_spec backlight_gpio = GPIO_DT_SPEC_GET(DT_ALIAS(backlight), gpios);
#endif

/* Screen Dimensions */
#define SCREEN_W 240
#define SCREEN_H 240
#define CX       120
#define CY       120

/* Container & Bubble Geometry */
#define CONTAINER_RADIUS 82.0f
#define BUBBLE_W         52.0f
#define BUBBLE_H         26.0f
#define BUBBLE_HALF_W    (BUBBLE_W / 2.0f)   /* 26px */
#define BUBBLE_HALF_H    (BUBBLE_H / 2.0f)   /* 13px */

/* Maximum travel distance before hitting container wall */
#define MAX_DISP_X       (CONTAINER_RADIUS - BUBBLE_HALF_W)  /* 56px */
#define MAX_DISP_Y       (CONTAINER_RADIUS - BUBBLE_HALF_H)  /* 69px */

/* Relaxed Level Threshold: +/- 5.0 degrees for easy level detection */
#define LEVEL_THRESH_DEG 5.0f

/* DMIC Settings */
#define AUDIO_SAMPLE_RATE 16000
#define AUDIO_BIT_WIDTH   16
#define BYTES_PER_SAMPLE  (AUDIO_BIT_WIDTH / 8)
#define NUM_CHANNELS      1
#define SAMPLES_PER_BLOCK (AUDIO_SAMPLE_RATE / 20) /* 50ms block */
#define BLOCK_SIZE        (BYTES_PER_SAMPLE * NUM_CHANNELS * SAMPLES_PER_BLOCK)
#define BLOCK_COUNT       12

K_MEM_SLAB_DEFINE_STATIC(audio_mem_slab, BLOCK_SIZE, BLOCK_COUNT, 4);

/* Audio thread */
#define AUDIO_THREAD_STACK_SIZE 2048
#define AUDIO_THREAD_PRIORITY   2
K_THREAD_STACK_DEFINE(audio_stack, AUDIO_THREAD_STACK_SIZE);
static struct k_thread audio_thread_data;
static atomic_t g_sound_level = ATOMIC_INIT(0);
static atomic_t g_raw_rms     = ATOMIC_INIT(0);

/* Shared telemetry variables between Telemetry Thread and UI Thread */
static volatile float g_shared_eff_ax = 0.0f;
static volatile float g_shared_eff_ay = 0.0f;
static volatile float g_shared_deg_x  = 0.0f;
static volatile float g_shared_deg_y  = 0.0f;
static volatile bool  g_shared_is_level = false;
static volatile uint32_t g_shared_tare_banner = 0;

/* Dedicated 30Hz Real-Time BLE Telemetry Thread */
#define TELEMETRY_THREAD_STACK_SIZE 2048
#define TELEMETRY_THREAD_PRIORITY   3
K_THREAD_STACK_DEFINE(telemetry_stack, TELEMETRY_THREAD_STACK_SIZE);
static struct k_thread telemetry_thread_data;

/* ==========================================================
 * BLE GATT Service Definition (Proposal A)
 * Custom UUID:
 *  Service: 12345678-1234-5678-1234-56789abcdef0
 *  Data Char: 12345678-1234-5678-1234-56789abcdef1
 * ========================================================== */
#define BT_UUID_LEVEL_SERV_VAL \
	BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef0)
#define BT_UUID_LEVEL_DATA_VAL \
	BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef1)

#define BT_UUID_LEVEL_SERV BT_UUID_DECLARE_128(BT_UUID_LEVEL_SERV_VAL)
#define BT_UUID_LEVEL_DATA BT_UUID_DECLARE_128(BT_UUID_LEVEL_DATA_VAL)

struct __packed ble_level_packet {
	int16_t roll_x10;    /* Roll in 0.1 deg: e.g. 125 = +12.5 deg */
	int16_t pitch_x10;   /* Pitch in 0.1 deg: e.g. -45 = -4.5 deg */
	uint8_t sound_level; /* 0 - 100 % */
	uint8_t is_level;    /* 1 if level, 0 if tilted */
	int16_t raw_rms;     /* PDM RMS amplitude */
	uint16_t seq;        /* Sequence counter */
};

static struct ble_level_packet g_ble_pkt;
static bool g_ble_notify_enabled = false;
static struct bt_conn *g_current_conn = NULL;
static atomic_t g_ble_conn_state = ATOMIC_INIT(0); /* 0: Adv, 1: Conn */

static void level_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	g_ble_notify_enabled = (value == BT_GATT_CCC_NOTIFY);
	printk("BLE Notify %s\n", g_ble_notify_enabled ? "ENABLED" : "DISABLED");
}

static ssize_t read_level_data(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			       void *buf, uint16_t len, uint16_t offset)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(attr);
	return bt_gatt_attr_read(conn, attr, buf, len, offset, &g_ble_pkt, sizeof(g_ble_pkt));
}

BT_GATT_SERVICE_DEFINE(level_svc,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_LEVEL_SERV),
	BT_GATT_CHARACTERISTIC(BT_UUID_LEVEL_DATA,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ,
			       read_level_data, NULL, &g_ble_pkt),
	BT_GATT_CCC(level_ccc_cfg_changed,
		    BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static const struct bt_data sd[] = {
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_LEVEL_SERV_VAL),
};

static void le_param_updated(struct bt_conn *conn, uint16_t interval,
			     uint16_t latency, uint16_t timeout)
{
	printk("BLE Conn Params Updated: interval=%u (%.2f ms), latency=%u, timeout=%u\n",
	       interval, (double)(interval * 1.25), latency, timeout);
}

static void ble_connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		printk("BLE connection failed (err 0x%02x)\n", err);
	} else {
		g_current_conn = bt_conn_ref(conn);
		atomic_set(&g_ble_conn_state, 1);
		printk("BLE Connected to Central!\n");

		/* Request low-latency connection interval (7.5ms - 15.0ms) for high-speed Web Bluetooth */
		static const struct bt_le_conn_param fast_param = {
			.interval_min = 6,  /* 7.5 ms */
			.interval_max = 12, /* 15.0 ms */
			.latency = 0,
			.timeout = 400,
		};
		int ret_p = bt_conn_le_param_update(conn, &fast_param);
		printk("Requested fast connection interval (7.5-15ms): %d\n", ret_p);
	}
}

static void ble_disconnected(struct bt_conn *conn, uint8_t reason)
{
	printk("BLE Disconnected (reason 0x%02x)\n", reason);
	if (g_current_conn) {
		bt_conn_unref(g_current_conn);
		g_current_conn = NULL;
	}
	atomic_set(&g_ble_conn_state, 0);
	g_ble_notify_enabled = false;

	/* Restart advertising */
	int err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
	if (err) {
		printk("Restarting advertising failed: %d\n", err);
	} else {
		printk("BLE advertising restarted\n");
	}
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = ble_connected,
	.disconnected = ble_disconnected,
	.le_param_updated = le_param_updated,
};

/* LVGL UI Widgets */
static lv_obj_t *outer_dial;
static lv_obj_t *vial_box;
static lv_obj_t *vial_line_left;
static lv_obj_t *vial_line_right;
static lv_obj_t *bubble_obj;
static lv_obj_t *bubble_glint;
static lv_obj_t *status_badge;
static lv_obj_t *ble_label;
static lv_obj_t *angle_label;
static lv_obj_t *mic_arc_full;
static lv_obj_t *mic_label;

/* Devices */
static const struct device *display_dev;
static const struct device *imu_dev;
static const struct device *dmic_dev;

/* Audio background capture thread */
static void audio_thread_entry(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	printk("DMIC audio thread starting...\n");
	int ret = dmic_trigger(dmic_dev, DMIC_TRIGGER_START);
	if (ret != 0) {
		printk("ERROR: DMIC start failed: %d\n", ret);
		return;
	}
	printk("DMIC hardware started successfully.\n");

	while (1) {
		void *buffer = NULL;
		size_t size = 0;
		ret = dmic_read(dmic_dev, 0, &buffer, &size, 1000);

		if (ret == 0 && size > 0 && buffer != NULL) {
			int16_t *samples = (int16_t *)buffer;
			size_t total_samples = size / sizeof(int16_t);

			/* Pass 1: Compute DC offset (mean) */
			int64_t sum = 0;
			for (size_t i = 0; i < total_samples; i++) {
				sum += samples[i];
			}
			int32_t mean = (int32_t)(sum / (int64_t)total_samples);

			/* Pass 2: Compute true AC RMS (variance around DC mean) */
			int64_t sum_sq = 0;
			for (size_t i = 0; i < total_samples; i++) {
				int32_t d = samples[i] - mean;
				sum_sq += (int64_t)d * d;
			}
			k_mem_slab_free(&audio_mem_slab, buffer);

			int rms = (int)sqrt((double)sum_sq / (double)total_samples);
			atomic_set(&g_raw_rms, rms);

			/* Adaptive Noise Floor Tracking:
			 * Background electrical/ambient noise floor on XIAO BLE Sense sits at ~50-60 RMS.
			 * We track the noise floor and add a +12 RMS noise gate so silence reliably reads 0%.
			 */
			static int ambient_floor = 55;
			if (rms < ambient_floor) {
				ambient_floor = rms;
			} else if (rms < 110) {
				ambient_floor = (ambient_floor * 63 + rms) / 64;
			}

			int active_rms = rms - (ambient_floor + 12);
			if (active_rms < 0) {
				active_rms = 0;
			}

			int raw_level = (active_rms * 100) / 450;
			if (raw_level > 100) {
				raw_level = 100;
			}

			/* Studio-Grade VU Meter Ballistics: Instant Attack, Smooth Decay */
			static float smooth_level = 0.0f;
			float target = (float)raw_level;
			if (target > smooth_level) {
				smooth_level = target; /* Instant peak response */
			} else {
				smooth_level += 0.22f * (target - smooth_level); /* Organic smooth drop */
				if (smooth_level < 0.8f) {
					smooth_level = 0.0f;
				}
			}

			atomic_set(&g_sound_level, (int)smooth_level);

			/* Drain backlog buffers so RX queue never overflows */
			void *extra_buf = NULL;
			size_t extra_sz = 0;
			while (dmic_read(dmic_dev, 0, &extra_buf, &extra_sz, 0) == 0) {
				if (extra_buf) {
					k_mem_slab_free(&audio_mem_slab, extra_buf);
				}
			}
		} else {
			static int last_dmic_err = 0;
			if (ret != last_dmic_err) {
				last_dmic_err = ret;
				printk("dmic_read status changed: %d, restarting PDM hardware...\n", ret);
			}
			/* Auto-recover if PDM hardware halted or queue overflowed */
			dmic_trigger(dmic_dev, DMIC_TRIGGER_STOP);
			k_sleep(K_MSEC(20));
			dmic_trigger(dmic_dev, DMIC_TRIGGER_START);
			k_sleep(K_MSEC(20));
		}
	}
}

/* Dedicated Real-Time 30Hz Telemetry & BLE Notification Thread */
static void telemetry_thread_entry(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	printk("Telemetry BLE thread starting (rock-solid 30.0 Hz)...\n");

	float f_ax = 0.0f, f_ay = 0.0f;
	const float alpha = 0.35f;

	float tare_ax = 0.0f, tare_ay = 0.0f;
	uint32_t tare_cooldown = 0;
	bool boot_calibrated = false;
	uint32_t telem_count = 0;

	while (1) {
		int64_t t0 = k_uptime_get();

		if (tare_cooldown > 0) {
			tare_cooldown--;
		}

		if (imu_dev && device_is_ready(imu_dev)) {
			struct sensor_value ax, ay, az;
			if (sensor_sample_fetch_chan(imu_dev, SENSOR_CHAN_ACCEL_XYZ) == 0) {
				sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_X, &ax);
				sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_Y, &ay);
				sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_Z, &az);

				float raw_ax = (float)sensor_value_to_double(&ax);
				float raw_ay = (float)sensor_value_to_double(&ay);
				float raw_az = (float)sensor_value_to_double(&az);

				f_ax += alpha * (raw_ax - f_ax);
				f_ay += alpha * (raw_ay - f_ay);

				/* Initial Boot Tare: after ~0.5s (15 telemetry samples) */
				if (!boot_calibrated && telem_count >= 15) {
					tare_ax = f_ax;
					tare_ay = f_ay;
					boot_calibrated = true;
					g_shared_tare_banner = 35;
					printk("Initial boot tare set: X=%.2f, Y=%.2f\n", (double)tare_ax, (double)tare_ay);
				}

				/* Tap / Clap Tare Trigger */
				float a_mag = sqrtf(raw_ax * raw_ax + raw_ay * raw_ay + raw_az * raw_az);
				float jerk = fabsf(a_mag - 9.80665f);
				int current_sound = (int)atomic_get(&g_sound_level);

				if ((current_sound >= 85 || jerk >= 6.0f) && tare_cooldown == 0 && boot_calibrated) {
					tare_ax = f_ax;
					tare_ay = f_ay;
					tare_cooldown = 30; /* ~1 sec at 30Hz */
					g_shared_tare_banner = 40;
					printk("TARE ZERO SET! by %s\n", (current_sound >= 85) ? "CLAP" : "TAP");
				}

				/* Relative acceleration from zero */
				float eff_ax = f_ax - tare_ax;
				float eff_ay = f_ay - tare_ay;

				float deg_x = asinf(fmaxf(-1.0f, fminf(1.0f, eff_ax / 9.80665f))) * (180.0f / M_PI);
				float deg_y = asinf(fmaxf(-1.0f, fminf(1.0f, eff_ay / 9.80665f))) * (180.0f / M_PI);
				bool is_level = (fabsf(deg_x) <= LEVEL_THRESH_DEG) && (fabsf(deg_y) <= LEVEL_THRESH_DEG);

				/* Share with UI thread */
				g_shared_eff_ax = eff_ax;
				g_shared_eff_ay = eff_ay;
				g_shared_deg_x = deg_x;
				g_shared_deg_y = deg_y;
				g_shared_is_level = is_level;

				/* Real-Time BLE Notification */
				g_ble_pkt.roll_x10    = (int16_t)(deg_x * 10.0f);
				g_ble_pkt.pitch_x10   = (int16_t)(deg_y * 10.0f);
				g_ble_pkt.sound_level = (uint8_t)current_sound;
				g_ble_pkt.is_level    = (uint8_t)(is_level ? 1 : 0);
				g_ble_pkt.raw_rms     = (int16_t)atomic_get(&g_raw_rms);
				g_ble_pkt.seq++;

				if (g_ble_notify_enabled && g_current_conn) {
					bt_gatt_notify(g_current_conn, &level_svc.attrs[1],
						       &g_ble_pkt, sizeof(g_ble_pkt));
				}
			}
		}

		telem_count++;
		/* Target 30.0 Hz (33 ms cycle time) */
		int64_t elapsed = k_uptime_get() - t0;
		int32_t sleep_ms = 33 - (int32_t)elapsed;
		if (sleep_ms < 5) {
			sleep_ms = 5;
		}
		k_sleep(K_MSEC(sleep_ms));
	}
}

static void setup_ui(void)
{
	lv_obj_t *scr = lv_screen_active();
	lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
	lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

	/* 1. Seamless Audio VU Indicator Ring:
	 * Background track is completely transparent so in silence, the outer perimeter is 100% pure jet black,
	 * blending seamlessly into the physical glass bezel without drawing an artificial boundary.
	 */
	mic_arc_full = lv_arc_create(scr);
	lv_obj_set_size(mic_arc_full, 236, 236);
	lv_obj_center(mic_arc_full);
	lv_arc_set_rotation(mic_arc_full, 270); /* Starts at 12 o'clock (top) */
	lv_arc_set_bg_angles(mic_arc_full, 0, 360);
	lv_arc_set_range(mic_arc_full, 0, 100);
	lv_arc_set_value(mic_arc_full, 0);
	lv_obj_remove_style(mic_arc_full, NULL, LV_PART_KNOB);
	lv_obj_set_style_arc_width(mic_arc_full, 0, LV_PART_MAIN);
	lv_obj_set_style_arc_opa(mic_arc_full, LV_OPA_0, LV_PART_MAIN);
	lv_obj_set_style_arc_width(mic_arc_full, 4, LV_PART_INDICATOR);
	lv_obj_set_style_arc_color(mic_arc_full, lv_color_hex(0x06B6D4), LV_PART_INDICATOR);
	lv_obj_remove_flag(mic_arc_full, LV_OBJ_FLAG_CLICKABLE);

	/* 2. Spirit Level Dial Container (Diameter 168px)
	 * Pure jet black background and razor-thin dark graphite border seamlessly meld into bezel.
	 */
	outer_dial = lv_obj_create(scr);
	lv_obj_set_size(outer_dial, 168, 168);
	lv_obj_center(outer_dial);
	lv_obj_set_style_radius(outer_dial, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_bg_color(outer_dial, lv_color_hex(0x000000), 0);
	lv_obj_set_style_bg_opa(outer_dial, LV_OPA_COVER, 0);
	lv_obj_set_style_border_color(outer_dial, lv_color_hex(0x18181B), 0);
	lv_obj_set_style_border_width(outer_dial, 1, 0);
	lv_obj_remove_flag(outer_dial, LV_OBJ_FLAG_SCROLLABLE);

	/* Subtle Guide Crosshairs */
	static lv_point_precise_t ch_h[2] = { {40, 120}, {200, 120} };
	lv_obj_t *line_h = lv_line_create(scr);
	lv_line_set_points(line_h, ch_h, 2);
	lv_obj_set_style_line_width(line_h, 1, 0);
	lv_obj_set_style_line_color(line_h, lv_color_hex(0x18181B), 0);

	static lv_point_precise_t ch_v[2] = { {120, 40}, {120, 200} };
	lv_obj_t *line_v = lv_line_create(scr);
	lv_line_set_points(line_v, ch_v, 2);
	lv_obj_set_style_line_width(line_v, 1, 0);
	lv_obj_set_style_line_color(line_v, lv_color_hex(0x18181B), 0);

	/* 3. Vial Level Index Target Box & Lines (|  |) */
	vial_box = lv_obj_create(scr);
	lv_obj_set_size(vial_box, 62, 34);
	lv_obj_center(vial_box);
	lv_obj_set_style_radius(vial_box, 17, 0);
	lv_obj_set_style_bg_opa(vial_box, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_color(vial_box, lv_color_hex(0x0284C7), 0);
	lv_obj_set_style_border_width(vial_box, 2, 0);
	lv_obj_remove_flag(vial_box, LV_OBJ_FLAG_SCROLLABLE);

	/* Left Index Line | */
	static lv_point_precise_t left_tick[2] = { {104, 107}, {104, 133} };
	vial_line_left = lv_line_create(scr);
	lv_line_set_points(vial_line_left, left_tick, 2);
	lv_obj_set_style_line_width(vial_line_left, 2, 0);
	lv_obj_set_style_line_color(vial_line_left, lv_color_hex(0x0284C7), 0);

	/* Right Index Line | */
	static lv_point_precise_t right_tick[2] = { {136, 107}, {136, 133} };
	vial_line_right = lv_line_create(scr);
	lv_line_set_points(vial_line_right, right_tick, 2);
	lv_obj_set_style_line_width(vial_line_right, 2, 0);
	lv_obj_set_style_line_color(vial_line_right, lv_color_hex(0x0284C7), 0);

	/* 4. Horizontal Oval Bubble (52x26 px) */
	bubble_obj = lv_obj_create(scr);
	lv_obj_set_size(bubble_obj, (int32_t)BUBBLE_W, (int32_t)BUBBLE_H);
	lv_obj_center(bubble_obj);
	lv_obj_set_style_radius(bubble_obj, 13, 0);
	lv_obj_set_style_bg_color(bubble_obj, lv_color_hex(0x06B6D4), 0);
	lv_obj_set_style_bg_opa(bubble_obj, LV_OPA_80, 0);
	lv_obj_set_style_border_color(bubble_obj, lv_color_hex(0x67E8F9), 0);
	lv_obj_set_style_border_width(bubble_obj, 2, 0);
	lv_obj_remove_flag(bubble_obj, LV_OBJ_FLAG_SCROLLABLE);

	/* Bubble Top Glass Glint / Highlight (24x6 px) */
	bubble_glint = lv_obj_create(bubble_obj);
	lv_obj_set_size(bubble_glint, 24, 6);
	lv_obj_align(bubble_glint, LV_ALIGN_TOP_MID, 0, 1);
	lv_obj_set_style_radius(bubble_glint, 3, 0);
	lv_obj_set_style_bg_color(bubble_glint, lv_color_hex(0xFFFFFF), 0);
	lv_obj_set_style_bg_opa(bubble_glint, LV_OPA_90, 0);
	lv_obj_set_style_border_width(bubble_glint, 0, 0);
	lv_obj_remove_flag(bubble_glint, LV_OBJ_FLAG_SCROLLABLE);

	/* 5. High-Visibility HUD Readouts */
	/* Top Big Status Badge */
	status_badge = lv_label_create(scr);
	lv_label_set_text(status_badge, "SEEKING LEVEL");
	lv_obj_set_style_text_color(status_badge, lv_color_hex(0x38BDF8), 0);
	lv_obj_set_style_text_font(status_badge, &lv_font_montserrat_18, 0);
	lv_obj_align(status_badge, LV_ALIGN_TOP_MID, 0, 12);

	/* BLE Connection Status Pill */
	ble_label = lv_label_create(scr);
	lv_label_set_text(ble_label, "BLE: ADV");
	lv_obj_set_style_text_color(ble_label, lv_color_hex(0x52525B), 0);
	lv_obj_set_style_text_font(ble_label, &lv_font_montserrat_14, 0);
	lv_obj_align(ble_label, LV_ALIGN_TOP_MID, 0, 32);

	/* Bottom Digital Degrees HUD */
	angle_label = lv_label_create(scr);
	lv_label_set_text(angle_label, "X: +0.0\xc2\xb0   Y: +0.0\xc2\xb0");
	lv_obj_set_style_text_color(angle_label, lv_color_hex(0xF4F4F5), 0);
	lv_obj_set_style_text_font(angle_label, &lv_font_montserrat_14, 0);
	lv_obj_align(angle_label, LV_ALIGN_BOTTOM_MID, 0, -28);

	/* Bottom Audio Power Percentage */
	mic_label = lv_label_create(scr);
	lv_label_set_text(mic_label, "MIC: 0%");
	lv_obj_set_style_text_color(mic_label, lv_color_hex(0x06B6D4), 0);
	lv_obj_set_style_text_font(mic_label, &lv_font_montserrat_14, 0);
	lv_obj_align(mic_label, LV_ALIGN_BOTTOM_MID, 0, -10);
}

int main(void)
{
	int ret;

	printk("\n\n==================================================\n");
	printk("XIAO nRF54L15 Oval Bubble Level + BLE GATT Boot\n");
	printk("Attitude & Audio BLE Notify Demo\n");
	printk("==================================================\n");

	/* Turn on Display Backlight */
#if HAS_BACKLIGHT
	if (gpio_is_ready_dt(&backlight_gpio)) {
		gpio_pin_configure_dt(&backlight_gpio, GPIO_OUTPUT_ACTIVE);
		gpio_pin_set_dt(&backlight_gpio, 1);
		printk("Backlight enabled on D6 (P2.08)\n");
	}
#endif

	/* 1. Init Display */
	display_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	if (!device_is_ready(display_dev)) {
		printk("ERROR: Display device NOT ready!\n");
		while (1) {
			k_sleep(K_MSEC(1000));
		}
	} else {
		printk("Display device (%s) is ready.\n", display_dev->name);
		ret = display_blanking_off(display_dev);
		printk("display_blanking_off returned %d\n", ret);
	}

	/* 2. Init IMU */
	imu_dev = DEVICE_DT_GET_ONE(st_lsm6dsl);
	if (!device_is_ready(imu_dev)) {
		printk("WARNING: IMU device NOT ready!\n");
	} else {
		printk("IMU device (%s) is ready.\n", imu_dev->name);
	}

	/* 3. Setup UI */
	setup_ui();
	lv_timer_handler();
	printk("Oval Bubble UI initial render completed.\n");

	/* 4. Init and Start DMIC */
	dmic_dev = DEVICE_DT_GET_OR_NULL(DT_ALIAS(dmic0));
	bool dmic_ready = false;
	if (dmic_dev && device_is_ready(dmic_dev)) {
		struct pcm_stream_cfg stream = {
			.pcm_width = AUDIO_BIT_WIDTH,
			.mem_slab  = &audio_mem_slab,
			.pcm_rate = AUDIO_SAMPLE_RATE,
			.block_size = BLOCK_SIZE,
		};
		struct dmic_cfg cfg = {
			.io = {
				.min_pdm_clk_freq = 1000000,
				.max_pdm_clk_freq = 3500000,
				.min_pdm_clk_dc   = 40,
				.max_pdm_clk_dc   = 60,
			},
			.streams = &stream,
			.channel = {
				.req_num_streams = 1,
				.req_num_chan = 1,
				.req_chan_map_lo = dmic_build_channel_map(0, 0, PDM_CHAN_LEFT),
			},
		};

		ret = dmic_configure(dmic_dev, &cfg);
		if (ret == 0) {
			dmic_ready = true;
			printk("DMIC configured successfully.\n");
			k_thread_create(&audio_thread_data, audio_stack,
					K_THREAD_STACK_SIZEOF(audio_stack),
					audio_thread_entry, NULL, NULL, NULL,
					AUDIO_THREAD_PRIORITY, 0, K_NO_WAIT);
			k_thread_name_set(&audio_thread_data, "dmic_audio");
		} else {
			printk("ERROR: DMIC configure failed: %d\n", ret);
		}
	}

	/* 5. Init Bluetooth GATT Server */
	ret = bt_enable(NULL);
	if (ret) {
		printk("Bluetooth init failed (err %d)\n", ret);
	} else {
		printk("Bluetooth initialized successfully.\n");
		ret = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
		if (ret) {
			printk("Advertising failed to start (err %d)\n", ret);
		} else {
			printk("BLE Advertising started: '%s'\n", CONFIG_BT_DEVICE_NAME);
		}
	}

	/* 6. Launch Dedicated Real-Time 30Hz Telemetry & BLE Thread */
	k_thread_create(&telemetry_thread_data, telemetry_stack,
			K_THREAD_STACK_SIZEOF(telemetry_stack),
			telemetry_thread_entry, NULL, NULL, NULL,
			TELEMETRY_THREAD_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&telemetry_thread_data, "telem_ble");

	char text_buf[48];
	uint32_t loop_count = 0;

	/* 2nd-Order Spring-Damper Liquid State for Display */
	float pos_x = 0.0f, pos_y = 0.0f;
	float vel_x = 0.0f, vel_y = 0.0f;

	const float dt = 0.020f;
	const float omega_sq = 110.0f;
	const float damping  = 13.0f;
	const float sensitivity = 7.0f; /* pixels per m/s^2 */

	bool prev_level = false;
	int prev_conn_state = -1;
	int prev_arc_sound = -1;
	int prev_col_idx = -1;

	printk("Entering decoupled 50fps UI loop...\n");

	while (1) {
		/* A. Fetch latest shared kinematics from telemetry thread */
		float eff_ax = g_shared_eff_ax;
		float eff_ay = g_shared_eff_ay;
		float deg_x  = g_shared_deg_x;
		float deg_y  = g_shared_deg_y;
		bool is_level = g_shared_is_level;

		/* Bubble moves opposite to gravity */
		float target_x = -eff_ax * sensitivity;
		float target_y = -eff_ay * sensitivity;

		/* Elliptical container wall clamp */
		float norm_x = target_x / MAX_DISP_X;
		float norm_y = target_y / MAX_DISP_Y;
		float dist_sq = norm_x * norm_x + norm_y * norm_y;
		if (dist_sq > 1.0f) {
			float scale = 1.0f / sqrtf(dist_sq);
			target_x *= scale;
			target_y *= scale;
		}

		/* Spring-Damper Physics Integration */
		float diff_x = target_x - pos_x;
		float diff_y = target_y - pos_y;

		float acc_x = omega_sq * diff_x - damping * vel_x;
		float acc_y = omega_sq * diff_y - damping * vel_y;

		vel_x += acc_x * dt;
		vel_y += acc_y * dt;

		pos_x += vel_x * dt;
		pos_y += vel_y * dt;

		/* Boundary Bounce */
		norm_x = pos_x / MAX_DISP_X;
		norm_y = pos_y / MAX_DISP_Y;
		dist_sq = norm_x * norm_x + norm_y * norm_y;
		if (dist_sq > 1.0f) {
			float scale = 1.0f / sqrtf(dist_sq);
			pos_x *= scale;
			pos_y *= scale;
			vel_x *= -0.2f;
			vel_y *= -0.2f;
		}

		/* Move Oval Bubble (partial update: only 52x26 px dirty rect!) */
		lv_obj_align(bubble_obj, LV_ALIGN_CENTER, (int32_t)pos_x, (int32_t)pos_y);

		if (is_level != prev_level) {
			prev_level = is_level;
			if (is_level) {
				/* High-Impact Camera Glow: Emerald Green */
				lv_obj_set_style_bg_color(bubble_obj, lv_color_hex(0x10B981), 0);
				lv_obj_set_style_border_color(bubble_obj, lv_color_hex(0x6EE7B7), 0);
				lv_obj_set_style_border_color(vial_box, lv_color_hex(0x10B981), 0);
				lv_obj_set_style_line_color(vial_line_left, lv_color_hex(0x10B981), 0);
				lv_obj_set_style_line_color(vial_line_right, lv_color_hex(0x10B981), 0);
			} else {
				/* Seeking State: Electric Cyan */
				lv_obj_set_style_bg_color(bubble_obj, lv_color_hex(0x06B6D4), 0);
				lv_obj_set_style_border_color(bubble_obj, lv_color_hex(0x67E8F9), 0);
				lv_obj_set_style_border_color(vial_box, lv_color_hex(0x0284C7), 0);
				lv_obj_set_style_line_color(vial_line_left, lv_color_hex(0x0284C7), 0);
				lv_obj_set_style_line_color(vial_line_right, lv_color_hex(0x0284C7), 0);
			}
		}

		/* Status Badge Display */
		if (g_shared_tare_banner > 0) {
			g_shared_tare_banner--;
			lv_obj_set_style_text_color(status_badge, lv_color_hex(0xFBBF24), 0);
			lv_label_set_text(status_badge, "★ ZERO SET ★");
		} else if (is_level) {
			lv_obj_set_style_text_color(status_badge, lv_color_hex(0x10B981), 0);
			lv_label_set_text(status_badge, "[ LEVEL OK ]");
		} else {
			lv_obj_set_style_text_color(status_badge, lv_color_hex(0x38BDF8), 0);
			lv_label_set_text(status_badge, "TILTED");
		}

		/* Readout HUD (10 FPS refresh) */
		if ((loop_count % 5) == 0) {
			snprintf(text_buf, sizeof(text_buf), "X: %+.1f\xc2\xb0   Y: %+.1f\xc2\xb0",
				 (double)deg_x, (double)deg_y);
			lv_label_set_text(angle_label, text_buf);
		}

		/* B. Update 360-Degree Full Perimeter Audio Ring */
		int sound_level = (int)atomic_get(&g_sound_level);
		if ((loop_count % 10) == 0 && abs(sound_level - prev_arc_sound) >= 3) {
			prev_arc_sound = sound_level;
			lv_arc_set_value(mic_arc_full, sound_level);

			int col_idx = (sound_level > 65) ? 2 : (sound_level > 30) ? 1 : 0;
			if (col_idx != prev_col_idx) {
				prev_col_idx = col_idx;
				lv_color_t arc_col = (col_idx == 2) ? lv_color_hex(0xEF4444) :
						     (col_idx == 1) ? lv_color_hex(0xF59E0B) :
								      lv_color_hex(0x06B6D4);
				lv_obj_set_style_arc_color(mic_arc_full, arc_col, LV_PART_INDICATOR);
				lv_obj_set_style_text_color(mic_label, arc_col, 0);
			}
		}

		if ((loop_count % 15) == 0) {
			snprintf(text_buf, sizeof(text_buf), "MIC: %d%%", sound_level);
			lv_label_set_text(mic_label, text_buf);
		}

		/* C. Update BLE Connection Status Badge & Auto-Advertising */
		int conn_state = (int)atomic_get(&g_ble_conn_state);
		if (conn_state != prev_conn_state) {
			prev_conn_state = conn_state;
			if (conn_state == 1) {
				lv_label_set_text(ble_label, "BLE: CONNECTED");
				lv_obj_set_style_text_color(ble_label, lv_color_hex(0x38BDF8), 0);
			} else {
				lv_label_set_text(ble_label, "BLE: ADV");
				lv_obj_set_style_text_color(ble_label, lv_color_hex(0x64748B), 0);
			}
		}

		/* Guarantee continuous advertising when disconnected */
		if (conn_state == 0 && (loop_count % 50) == 0) {
			bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
		}

		lv_timer_handler();
		loop_count++;
		k_sleep(K_MSEC(20)); /* ~50 FPS UI loop */
	}

	return 0;
}
