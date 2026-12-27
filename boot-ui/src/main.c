
/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L

#include <lvgl/lvgl.h>
#include <lvgl/drivers/display/lv_linux_drm.h>
#include <lvgl/drivers/indev/lv_evdev.h>
#include <sbos/sbos.h>

#include <signal.h>
#include <stdio.h>
#include <stdint.h>
#include <time.h>

static volatile sig_atomic_t running = 1;

static struct sbos_registry registry;
static lv_group_t *group;
static lv_obj_t *entries;
static lv_obj_t *details;
static lv_obj_t *status;
static lv_obj_t *rescan_button;
static lv_obj_t *exit_button;

static void stop_signal(int sig)
{
    (void)sig;
    running = 0;
}

static uint32_t tick_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (uint32_t)(
        (uint64_t)ts.tv_sec * 1000 +
        ts.tv_nsec / 1000000);
}

static lv_obj_t *make_label(lv_obj_t *parent,
                            const char *text,
                            const lv_font_t *font,
                            uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);

    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(
        label, lv_color_hex(color), 0);

    return label;
}

static lv_obj_t *make_button(lv_obj_t *parent,
                             const char *text)
{
    lv_obj_t *button = lv_button_create(parent);

    lv_obj_set_height(button, 48);
    lv_obj_set_style_bg_color(
        button, lv_color_hex(0x26374a), 0);

    lv_obj_t *label = make_label(
        button, text,
        &lv_font_montserrat_18, 0xffffff);

    lv_obj_center(label);

    lv_group_add_obj(group, button);

    return button;
}

static void select_entry(lv_event_t *event)
{
    const struct sbos_boot_record *record =
        lv_event_get_user_data(event);

    char text[1024];

    snprintf(text, sizeof(text),
        "System: %.200s\n"
        "Device: %.120s\n"
        "Label: %.100s\n"
        "Filesystem: %.32s\n"
        "Kernel: %.180s\n"
        "Files: %s\n\n"
        "Boot execution disabled in Test21.",
        record->entry.title,
        record->device,
        record->entry.label,
        record->fs.type,
        record->entry.kernel,
        record->files_present
            ? "Present" : "Missing or unsupported");

    lv_label_set_text(details, text);
}

static void scan_entries(void)
{
    lv_obj_clean(entries);
    sbos_registry_free(&registry);
    registry = (struct sbos_registry){0};

    lv_label_set_text(details,
        "Select an operating system.");

    lv_label_set_text(status, "Scanning storage...");

    int result = sbos_collect_all(&registry);

    for (size_t i = 0; i < registry.count; ++i) {
        struct sbos_boot_record *record =
            &registry.records[i];

        lv_obj_t *button = make_button(
            entries, record->entry.title);

        lv_obj_set_width(button, lv_pct(100));
        lv_obj_set_height(button, 64);

        lv_obj_add_event_cb(
            button, select_entry,
            LV_EVENT_CLICKED, record);
    }

    char text[128];

    snprintf(text, sizeof(text),
        "%zu boot entries%s",
        registry.count,
        result ? " | Scan incomplete" : "");

    lv_label_set_text(status, text);

    if (!registry.count)
        lv_label_set_text(details,
            "No operating systems detected.");
}

static void rescan_event(lv_event_t *event)
{
    (void)event;
    scan_entries();
}

static void exit_event(lv_event_t *event)
{
    (void)event;
    running = 0;
}

static void input_discovered(lv_indev_t *indev,
                             lv_evdev_type_t type,
                             void *data)
{
    (void)data;

    if (type == LV_EVDEV_TYPE_KEY) {
        lv_indev_set_group(indev, group);
    } else if (type == LV_EVDEV_TYPE_REL) {
        lv_obj_t *cursor =
            lv_label_create(lv_layer_top());

        lv_label_set_text(cursor, LV_SYMBOL_PLUS);
        lv_obj_set_style_text_color(
            cursor, lv_color_hex(0xffffff), 0);

        lv_indev_set_cursor(indev, cursor);
    }

    fprintf(stderr,
        "[SBOS UI] Input detected: %d\n", (int)type);
}

static void create_ui(void)
{
    lv_obj_t *screen = lv_screen_active();

    lv_obj_set_style_bg_color(
        screen, lv_color_hex(0x101620), 0);

    lv_obj_set_style_pad_all(screen, 20, 0);
    lv_obj_set_style_pad_row(screen, 12, 0);
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);

    make_label(screen, "SBOS",
        &lv_font_montserrat_32, 0x69b7ff);

    make_label(screen,
        "Single-board Boot OS | Boot Manager",
        &lv_font_montserrat_18, 0xb0bfd0);

    lv_obj_t *body = lv_obj_create(screen);

    lv_obj_set_width(body, lv_pct(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_bg_color(
        body, lv_color_hex(0x192330), 0);
    lv_obj_set_style_border_width(body, 0, 0);

    entries = lv_obj_create(body);

    lv_obj_set_width(entries, lv_pct(45));
    lv_obj_set_height(entries, lv_pct(100));
    lv_obj_set_flex_flow(
        entries, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_color(
        entries, lv_color_hex(0x101620), 0);
    lv_obj_set_style_border_width(entries, 0, 0);

    details = make_label(body,
        "Select an operating system.",
        &lv_font_montserrat_18, 0xe2e8f0);

    lv_obj_set_flex_grow(details, 1);
    lv_label_set_long_mode(
        details, LV_LABEL_LONG_WRAP);

    lv_obj_t *footer = lv_obj_create(screen);

    lv_obj_set_width(footer, lv_pct(100));
    lv_obj_set_height(footer, 76);
    lv_obj_set_flex_flow(footer, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(footer,
        LV_FLEX_ALIGN_START,
        LV_FLEX_ALIGN_CENTER,
        LV_FLEX_ALIGN_CENTER);

    lv_obj_set_style_bg_color(
        footer, lv_color_hex(0x192330), 0);
    lv_obj_set_style_border_width(footer, 0, 0);

    rescan_button = make_button(footer, "Rescan");
    exit_button = make_button(footer, "Console");

    lv_obj_add_event_cb(rescan_button,
        rescan_event, LV_EVENT_CLICKED, NULL);

    lv_obj_add_event_cb(exit_button,
        exit_event, LV_EVENT_CLICKED, NULL);

    status = make_label(footer, "Ready",
        &lv_font_montserrat_14, 0xb0bfd0);

    scan_entries();
}

int main(void)
{
    signal(SIGINT, stop_signal);
    signal(SIGTERM, stop_signal);

    lv_init();
    lv_tick_set_cb(tick_ms);

    char *device = lv_linux_drm_find_device_path();

    if (!device) {
        fprintf(stderr, "[SBOS UI] No DRM device\n");
        lv_deinit();
        return 1;
    }

    fprintf(stderr, "[SBOS UI] DRM: %s\n", device);

    lv_display_t *display = lv_linux_drm_create();

    if (!display ||
        lv_linux_drm_set_file(display, device, -1)
            != LV_RESULT_OK) {

        fprintf(stderr,
            "[SBOS UI] DRM initialization failed\n");

        lv_free(device);
        lv_deinit();
        return 1;
    }

    lv_free(device);

    group = lv_group_create();
    lv_group_set_default(group);

    create_ui();

    bool discovery_started =
        lv_evdev_discovery_start(
            input_discovered, NULL) == LV_RESULT_OK;

    if (!discovery_started)
        fprintf(stderr,
            "[SBOS UI] Input discovery failed\n");

    fprintf(stderr, "[SBOS UI] Ready\n");

    while (running) {
        lv_timer_handler();

        struct timespec delay = {
            .tv_sec = 0,
            .tv_nsec = 5000000
        };

        nanosleep(&delay, NULL);
    }

    if (discovery_started)
        lv_evdev_discovery_stop();

    lv_deinit();
    sbos_registry_free(&registry);

    fprintf(stderr, "[SBOS UI] Console restored\n");

    return 0;
}
