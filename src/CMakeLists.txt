SET(SOURCES ui_screen_intro.c
    ui_screen_setup.c
    ui_screen_status.c
    ui.c
    ui_comp_hook.c
    ui_helpers.c
    ui_events.c
    ui_img_front_cover_png.c
    ui_img_cap_png.c
    ui_img_cat1_png.c
    ui_img_ap_qr_png.c
    ui_img_ipaddress_png.c
    ui_img_printer_png.c
    ui_img_ams_png.c
    ui_img_swing_png.c
    ui_img_stage_1_png.c
    ui_img_print_status_png.c
    ui_img_print_head_png.c
    ui_img_empty_png.c
    ui_img_ams_box_png.c
    ui_img_cat2_png.c
    ui_img_cat3_png.c
    ui_img_front_cover_copy_png.c
    ui_img_stage0_png.c
    ui_img_stage1_png.c
    ui_img_stage13_png.c
    ui_img_stage14_png.c
    ui_img_stage2_png.c
    ui_img_stage24_png.c
    ui_img_stage255_png.c
    ui_img_stage4_png.c
    ui_img_stage5_png.c
    ui_img_stage8_png.c
    fonts/ui_font_orangekid32.c)

add_library(ui ${SOURCES})
