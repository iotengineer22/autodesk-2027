/*
 * Seeed XIAO nRF54L15 Sense + XIAO Round Display Demo
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/audio/dmic.h>
#include <zephyr/sys/atomic.h>
#include <lvgl.h>
#include <stdio.h>
#include <math.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(xiao_app, LOG_LEVEL_INF);

/* Backlight GPIO */
#define HAS_BACKLIGHT DT_NODE_EXISTS(DT_ALIAS(backlight))
#if HAS_BACKLIGHT
static const struct gpio_dt_spec backlight_gpio = GPIO_DT_SPEC_GET(DT_ALIAS(backlight), gpios);
#endif

/* DMIC Settings */
#define AUDIO_SAMPLE_RATE 16000
#define AUDIO_BIT_WIDTH   16
#define BYTES_PER_SAMPLE  (AUDIO_BIT_WIDTH / 8)
#define NUM_CHANNELS      2
/* 50ms block */
#define SAMPLES_PER_BLOCK (AUDIO_SAMPLE_RATE / 20)
#define BLOCK_SIZE        (BYTES_PER_SAMPLE * NUM_CHANNELS * SAMPLES_PER_BLOCK)
#define BLOCK_COUNT       6

K_MEM_SLAB_DEFINE_STATIC(audio_mem_slab, BLOCK_SIZE, BLOCK_COUNT, 4);

/* Audio thread */
#define AUDIO_THREAD_STACK_SIZE 2048
#define AUDIO_THREAD_PRIORITY   5
K_THREAD_STACK_DEFINE(audio_stack, AUDIO_THREAD_STACK_SIZE);
static struct k_thread audio_thread_data;
static atomic_t g_sound_level = ATOMIC_INIT(0);
static atomic_t g_raw_rms = ATOMIC_INIT(0);

/* LVGL UI elements */
static lv_obj_t *level_circle;
static lv_obj_t *bubble;
static lv_obj_t *info_label;
static lv_obj_t *mic_bar;
static lv_obj_t *mic_label;

/* Devices */
static const struct device *display_dev;
static const struct device *imu_dev;
static const struct device *dmic_dev;

static void audio_thread_entry(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	printk("DMIC audio thread started.\n");

	while (1) {
		void *buffer = NULL;
		size_t size = 0;
		int ret = dmic_read(dmic_dev, 0, &buffer, &size, 1000);

		if (ret == 0 && size > 0 && buffer != NULL) {
			int16_t *samples = (int16_t *)buffer;
			size_t total_samples = size / sizeof(int16_t);
			size_t frames = total_samples / NUM_CHANNELS;

			int64_t sum_sq_l = 0;
			int64_t sum_sq_r = 0;

			for (size_t i = 0; i < frames; i++) {
				int32_t sl = samples[2 * i];
				int32_t sr = samples[2 * i + 1];
				sum_sq_l += sl * sl;
				sum_sq_r += sr * sr;
			}
			k_mem_slab_free(&audio_mem_slab, buffer);

			int rms_l = (int)sqrt((double)sum_sq_l / (double)frames);
			int rms_r = (int)sqrt((double)sum_sq_r / (double)frames);
			int max_rms = (rms_l > rms_r) ? rms_l : rms_r;

			atomic_set(&g_raw_rms, max_rms);

			/* Map RMS to 0 - 100 percentage.
			 * Ambient quiet room: ~60-120 RMS (shows ~0-5%)
			 * Normal conversation: ~300-500 RMS (shows ~30-60%)
			 * Strong voice / clapping: ~700+ RMS (shows ~90-100%)
			 */
			int active_rms = max_rms - 70;
			if (active_rms < 0) {
				active_rms = 0;
			}
			int level = (active_rms * 100) / 700;
			if (level > 100) {
				level = 100;
			}
			atomic_set(&g_sound_level, level);
		} else {
			if (ret != 0) {
				printk("dmic_read failed: %d\n", ret);
			}
			k_sleep(K_MSEC(20));
		}
	}
}

static void setup_ui(void)
{
	lv_obj_t *scr = lv_screen_active();
	/* Set bright blue background so any draw is immediately visible */
	lv_obj_set_style_bg_color(scr, lv_color_hex(0x003366), 0);
	lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

	/* Outer Level Boundary (Center 120, radius 60) */
	level_circle = lv_obj_create(scr);
	lv_obj_set_size(level_circle, 130, 130);
	lv_obj_align(level_circle, LV_ALIGN_TOP_MID, 0, 15);
	lv_obj_set_style_radius(level_circle, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_bg_color(level_circle, lv_color_hex(0x1C2533), 0);
	lv_obj_set_style_border_color(level_circle, lv_color_hex(0x3B82F6), 0);
	lv_obj_set_style_border_width(level_circle, 2, 0);

	/* Target Center Guide Circle */
	lv_obj_t *center_target = lv_obj_create(level_circle);
	lv_obj_set_size(center_target, 36, 36);
	lv_obj_center(center_target);
	lv_obj_set_style_radius(center_target, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_bg_opa(center_target, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_color(center_target, lv_color_hex(0x60A5FA), 0);
	lv_obj_set_style_border_width(center_target, 1, 0);

	/* Moving Bubble */
	bubble = lv_obj_create(level_circle);
	lv_obj_set_size(bubble, 24, 24);
	lv_obj_center(bubble);
	lv_obj_set_style_radius(bubble, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_bg_color(bubble, lv_color_hex(0x10B981), 0);
	lv_obj_set_style_border_width(bubble, 0, 0);

	/* Angle / Pitch-Roll Label */
	info_label = lv_label_create(scr);
	lv_label_set_text(info_label, "X: 0.0  Y: 0.0");
	lv_obj_set_style_text_color(info_label, lv_color_hex(0xFFFFFF), 0);
	lv_obj_set_style_text_font(info_label, &lv_font_montserrat_14, 0);
	lv_obj_align(info_label, LV_ALIGN_TOP_MID, 0, 152);

	/* Microphone Volume Bar */
	mic_bar = lv_bar_create(scr);
	lv_obj_set_size(mic_bar, 160, 12);
	lv_obj_align(mic_bar, LV_ALIGN_TOP_MID, 0, 175);
	lv_bar_set_range(mic_bar, 0, 100);
	lv_bar_set_value(mic_bar, 0, LV_ANIM_OFF);
	lv_obj_set_style_bg_color(mic_bar, lv_color_hex(0x334155), 0);
	lv_obj_set_style_bg_color(mic_bar, lv_color_hex(0xF59E0B), LV_PART_INDICATOR);

	/* Mic Text Status */
	mic_label = lv_label_create(scr);
	lv_label_set_text(mic_label, "MIC: 0 %");
	lv_obj_set_style_text_color(mic_label, lv_color_hex(0xFFD700), 0);
	lv_obj_set_style_text_font(mic_label, &lv_font_montserrat_14, 0);
	lv_obj_align(mic_label, LV_ALIGN_TOP_MID, 0, 195);
}

int main(void)
{
	int ret;

	printk("\n\n========================================\n");
	printk("XIAO nRF54L15 Sense + Round Display Boot\n");
	printk("========================================\n");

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

	/* 3. Build UI FIRST so display is completely rendered */
	setup_ui();
	lv_timer_handler();
	printk("UI initial render completed.\n");

	/* 4. Init and Start DMIC AFTER UI setup */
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
				.req_num_chan = NUM_CHANNELS,
				.req_chan_map_lo = dmic_build_channel_map(0, 0, PDM_CHAN_LEFT) |
						   dmic_build_channel_map(1, 0, PDM_CHAN_RIGHT),
			},
		};

		ret = dmic_configure(dmic_dev, &cfg);
		if (ret == 0) {
			ret = dmic_trigger(dmic_dev, DMIC_TRIGGER_START);
			if (ret == 0) {
				dmic_ready = true;
				printk("DMIC configured and started successfully.\n");
				/* Launch dedicated audio thread */
				k_thread_create(&audio_thread_data, audio_stack,
						K_THREAD_STACK_SIZEOF(audio_stack),
						audio_thread_entry, NULL, NULL, NULL,
						AUDIO_THREAD_PRIORITY, 0, K_NO_WAIT);
				k_thread_name_set(&audio_thread_data, "dmic_audio");
			} else {
				printk("ERROR: DMIC start failed: %d\n", ret);
			}
		} else {
			printk("ERROR: DMIC configure failed: %d\n", ret);
		}
	} else {
		printk("WARNING: DMIC device NOT ready!\n");
	}

	char text_buf[48];
	uint32_t loop_count = 0;

	printk("Entering main UI loop...\n");

	while (1) {
		/* A. Read IMU Accelerometer */
		if (imu_dev && device_is_ready(imu_dev)) {
			struct sensor_value ax, ay, az;
			ret = sensor_sample_fetch(imu_dev);
			if (ret == 0) {
				sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_X, &ax);
				sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_Y, &ay);
				sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_Z, &az);

				double x = sensor_value_to_double(&ax);
				double y = sensor_value_to_double(&ay);
				double z = sensor_value_to_double(&az);

				/* Calculate bubble offset (scale m/s^2 to screen pixels) */
				int offset_x = (int)(x * 5.0);
				int offset_y = (int)(-y * 5.0);

				if (offset_x > 45) offset_x = 45;
				if (offset_x < -45) offset_x = -45;
				if (offset_y > 45) offset_y = 45;
				if (offset_y < -45) offset_y = -45;

				lv_obj_align(bubble, LV_ALIGN_CENTER, offset_x, offset_y);

				/* Green when level, Cyan when tilted */
				if (abs(offset_x) <= 5 && abs(offset_y) <= 5) {
					lv_obj_set_style_bg_color(bubble, lv_color_hex(0x10B981), 0);
				} else {
					lv_obj_set_style_bg_color(bubble, lv_color_hex(0x06B6D4), 0);
				}

				if ((loop_count % 5) == 0) {
					snprintf(text_buf, sizeof(text_buf), "X:%+.1f Y:%+.1f", x, y);
					lv_label_set_text(info_label, text_buf);
				}

				if ((loop_count % 50) == 0) {
					printk("IMU: X=%+.2f Y=%+.2f Z=%+.2f | MIC: %d %% (RMS %d)\n",
					       x, y, z, (int)atomic_get(&g_sound_level),
					       (int)atomic_get(&g_raw_rms));
				}
			} else if ((loop_count % 50) == 0) {
				printk("IMU sample_fetch failed: %d\n", ret);
			}
		}

		/* B. Update UI with latest microphone reading */
		if (dmic_ready) {
			int sound_level = (int)atomic_get(&g_sound_level);
			lv_bar_set_value(mic_bar, sound_level, LV_ANIM_OFF);
			if ((loop_count % 5) == 0) {
				snprintf(text_buf, sizeof(text_buf), "MIC: %d %%", sound_level);
				lv_label_set_text(mic_label, text_buf);
			}
		}

		lv_timer_handler();
		loop_count++;
		k_sleep(K_MSEC(20));
	}

	return 0;
}
