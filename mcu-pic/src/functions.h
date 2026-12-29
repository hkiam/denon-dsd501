/* functions.h -- Prototypen, nach Modul. */
#ifndef DSD501_FUNCTIONS_H
#define DSD501_FUNCTIONS_H
#include <stdint.h>

/* C-Runtime bzw. Assembler */
uint16_t sprintf_ram(uint16_t w0, uint16_t fmt, ...);
uint16_t strcmp_(uint16_t w0, uint16_t w1);
uint16_t strcpy_(uint16_t w0, uint16_t w1);
uint16_t strlen_(uint16_t w0);
void memset_(uint16_t w0, uint8_t w1, uint16_t w2);
void memcpy_(uint16_t w0, uint16_t w1, uint16_t w2);
void strcat_(uint16_t w0, uint16_t w1);
void strncpy_(uint16_t w0, uint16_t w1, uint16_t w2);
uint16_t strncmp_(uint16_t w0, uint16_t w1, uint16_t w2);
void strncat_(uint16_t w0, uint16_t w1, uint16_t w2);
uint32_t divsi3_(uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3);
uint32_t umodsi3_(uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3);
uint32_t udivsi3_(uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3);

/* periph */
void uart1_puts(uint16_t arg0);
void timer1_stop(void);
void timer2_stop(void);
void timer3_stop(void);
void timer4_stop(void);
void timer5_stop(void);
void uart1_close(void);
void uart2_close(void);
void timer4_open(uint16_t arg0, uint16_t arg1);
void timer4_int_config(uint16_t arg0);
void timer2_open(uint16_t arg0, uint16_t arg1);
void timer2_int_config(uint16_t arg0);
void timer3_open(uint16_t arg0, uint16_t arg1);
void timer3_int_config(uint16_t arg0);
void uart1_int_config(uint16_t arg0);
void uart1_open(uint16_t arg0, uint16_t arg1, uint16_t arg2);
uint16_t uart1_getc(void);
void uart1_putc_raw(uint16_t arg0);
void uart2_int_config(uint16_t arg0);
void uart2_open(uint16_t arg0, uint16_t arg1, uint16_t arg2);
void i2c1_open(uint16_t arg0, uint16_t arg1);
void i2c1_idle(void);
void i2c1_start(void);
void i2c1_putc(uint8_t arg0);
void i2c1_stop(void);
uint16_t i2c1_gets(uint16_t arg0, uint16_t arg1, uint16_t arg2);
void cn_int_config(uint16_t arg0);
void i2c2_open(uint16_t arg0, uint16_t arg1);
void i2c2_idle(void);
void i2c2_putc(uint8_t arg0);
void i2c2_start(void);
void i2c2_stop(void);
uint16_t i2c1_restart(void);

/* netupdate */
void update_url_build(uint8_t arg0);
void update_xml_parse(uint16_t arg0, uint16_t arg1);
void update_send_credentials(void);
void update_cmd(uint8_t arg0, uint8_t arg1);
void update_query_mcu(void);
void update_query_dsp(void);
void update_query_module(void);
void update_report_url(uint16_t arg0);

/* board */
void update_download_start(uint16_t arg0, uint16_t arg1);
void pps_init(void);
void board_init(void);
void pps_lock(void);
void pps_unlock(void);

/* C-Runtime bzw. Assembler */
uint32_t flash_read_word(uint16_t w0, uint16_t w1);

/* bootflag */
uint16_t bootflag_read(void);

/* C-Runtime bzw. Assembler */
void bootflag_write(uint8_t w0);

/* link_ctrl */
void link_pins_init(void);
void link_wait_req_low_high(void);
void link_wait_module_boot(void);
void server_connect(void);
uint16_t playback_state(void);
void playback_control(uint16_t action);
void sys_command_ack(uint8_t arg0);

/* ui_update */
void ui_refresh(uint8_t area, uint8_t value);
void handle_remote_command(void);
void draw_wifi_strength(void);
void set_play_mode_flags(uint8_t arg0);
void link_dispatch(void);

/* link */
void link_req_poll(void);
void reg_write(uint8_t reg, uint8_t v1, uint8_t v2);
void reg_read_req(uint16_t reg);
void reg_read16(uint16_t reg);
void reg_write_block(uint16_t reg, uint16_t len, uint16_t src);
void cne_write(uint16_t reg);
void cne_write_ssid(uint16_t reg);
void link_send_long(uint8_t reg, uint16_t len, uint16_t src);
void block_read_req(uint16_t reg);
void module_power_cycle(void);
void link_receive(void);
void link_request_and_dispatch(uint8_t type, uint16_t reg);
void cne_command(uint16_t key, uint16_t read, uint16_t value);

/* nowplaying */
void parse_now_playing(uint16_t xml, uint16_t len);
void str_clear(uint16_t str);
void parse_wifi_list(uint16_t xml, uint16_t len);
void usb_autoplay_start(void);

/* system */
void system_boot(void);
void system_power_off(uint8_t arg0, uint8_t arg1);
void standby_control(uint8_t arg0);
void radio_autoplay(void);
void external_control_poll(void);
void stock_main(void);
void system_poll(void);

/* menu */
void menu_main(void);
void menu_network(void);
void menu_max_volume(void);
void menu_auto_standby(void);
void menu_network_control(void);
void menu_wps(void);
void menu_audyssey_test(void);
void menu_show_navigation_hint(void);
void menu_scroll_message_once(void);
void menu_scroll_text(uint16_t text);
void menu_netlink(void);
void menu_wps_button(void);
void menu_factory_reset(void);
void menu_language(void);

/* menu_update */
void menu_fw_update(void);
void fw_update_start(uint16_t arg0);
void menu_info(void);
void update_check_task(void);
void menu_version(void);
void menu_protection(void);
void menu_factory_reset_confirm(void);
void menu_dpms_mode(void);
void menu_develop_mode(void);
void menu_message_ok(void);
void menu_wait_progress(void);
void menu_network_standby(void);
void poll_inputs(void);
void menu_wifi_sharing(void);

/* oled */
void oled_i2c_init(void);
void oled_cmd_byte(uint8_t b);
void oled_data_byte(uint8_t b);
void oled_clear(void);
void oled_fill(void);
void oled_fill_page(void);
void oled_init(void);
void oled_off(void);
void oled_on(void);
void oled_test_pattern(void);
void oled_test_pattern_i2c1(void);
void oled_draw_char(uint8_t arg0, uint8_t arg1, uint8_t arg2, uint8_t arg3, uint8_t arg4);
void oled_draw_bitmap16_invert(uint16_t arg0, uint8_t arg1, uint8_t arg2, uint8_t arg3, uint8_t arg4);
void oled_draw_bitmap8(uint16_t arg0, uint8_t arg1, uint8_t arg2, uint8_t arg3);
void oled_draw_bitmap16(uint16_t arg0, uint8_t arg1, uint8_t arg2, uint8_t arg3, uint8_t arg4);
void oled_contrast(uint8_t level);
void oled_draw_ascii(uint16_t arg0, uint16_t arg1, uint8_t arg2, uint8_t arg3, uint8_t arg4, uint8_t arg5);
void oled_draw_text_ram(uint16_t len, uint16_t text, uint8_t x, uint8_t y, uint16_t scroll, uint8_t clear_to);

/* ui_views */
void draw_source_name(void);
void oled_show_volume(void);
void draw_main_menu_item(void);
void draw_network_menu_text(uint16_t arg0);
void draw_auto_standby_menu_item(void);
void draw_network_control_menu_item(void);
void draw_max_volume_item(uint8_t arg0);
void draw_test_mode_item(uint8_t arg0);
void draw_clock_menu_item(uint16_t arg0);
void draw_clock_submenu_text(uint16_t arg0);
uint16_t draw_time_zone_item(uint16_t arg0);
uint16_t draw_summer_time_item(uint16_t arg0);
void draw_clock_sync_result(void);
void draw_time_setting(void);
void oled_show_clock(uint8_t arg0);
void draw_factory_reset_item(uint16_t arg0);
void draw_language_item(uint16_t arg0);
void draw_fw_update_item(void);
void draw_update_run_item(void);
void draw_update_info_item(void);
uint16_t oled_text_width_ram(uint16_t text);
uint16_t oled_text_width(uint16_t text);
void draw_icon16(uint16_t width, uint16_t bitmap, uint8_t x, uint8_t fixed, uint8_t clear_to);
void draw_icon16_invert(uint16_t width, uint16_t bitmap, uint8_t x, uint8_t fixed, uint8_t clear_to);
void draw_progress_dots(uint8_t count);
void draw_icon8(uint16_t width, uint16_t bitmap, uint8_t x, uint8_t fixed);
void draw_text_pair_scroll(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3, uint8_t arg4, uint8_t arg5, uint16_t arg6);
void draw_hint_scroll(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3, uint8_t arg4, uint8_t arg5, uint16_t arg6);
void utf8_to_utf16(uint16_t len, uint16_t src, uint16_t dst);
uint16_t wstrlen(uint16_t text);
void oled_draw_text(uint16_t len, uint16_t text, uint8_t x, uint8_t y, uint16_t scroll, uint16_t clear_to);

/* buttons */
void draw_message_ok(uint16_t arg0);
void oled_draw_centered(uint16_t text);
void touch_pin_init(void);
void touch_poll(void);
void menu_key_hold(uint8_t reset);
void source_next(void);
void key_up(void);
void key_down(void);
void key_enter(void);
uint16_t button_push(void);
uint16_t button_hold(void);
void button_ext_hold(void);

/* amp */
void i2c1_init(void);
void amp_init(void);
void volume_set(uint8_t level);
void amp_mode_set(uint8_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3);
void amp_eq_write(uint8_t dev, uint16_t index, uint16_t b0_lo, uint16_t b0_hi, uint16_t b1_lo, uint16_t b1_hi, uint16_t b2_lo, uint16_t b2_hi, uint16_t a1_hi, uint16_t a1_lo, uint16_t a2_hi, uint16_t a2_lo);
void amp_eq_init(void);
void i2c1_write(uint8_t dev, uint16_t reg, uint16_t len, uint8_t no_stop, uint16_t src);
void i2c1_write_ack(uint8_t dev, uint16_t reg, uint16_t len, uint8_t no_stop, uint16_t src);
void i2c1_read(uint8_t dev, uint16_t len, uint16_t dst);
void amp_write(uint8_t dev, uint16_t reg, uint8_t value);
void amp_write_ack(uint8_t dev, uint16_t reg, uint8_t value);
void amp_write_block(uint8_t dev, uint16_t reg, uint16_t len, uint16_t src);
void i2c1_read_reg(uint8_t arg0, uint16_t arg1, uint16_t arg2);
void touch_read(uint8_t dev, uint16_t len);
void touch_write(uint8_t dev, uint16_t reg, uint8_t value);
void rtc_write(uint16_t reg, uint8_t value);
void rtc_read(uint16_t reg, uint16_t len);
void volume_up(void);
void volume_down(void);
void amp_mute(void);
void amp_unmute(void);
void amp_filter_off(void);
void amp_filter_on(void);
void fn_024b60(void);
void fn_024b66(void);
void amp_zero_detect_off(void);
void amp_zero_detect_on(void);

/* console */
void uart1_putc(uint8_t arg0);
void uart1_init(void);
void dsp_update(void);
void ISR_ATTR isr_uart1_rx(void);
void console_command(void);

/* dsp */
void ISR_ATTR isr_uart2_rx(void);
void uart2_putc(uint8_t arg0);
void uart2_init(void);
void dsp_pins_init(void);
uint32_t dsp_command(uint8_t write, uint16_t reg, uint16_t value);
void dsp_init(void);
void dsp_source(uint8_t arg0);
void dsp_testmode(uint8_t arg0, uint8_t arg1);
void dsp_init_flash(void);
void dsp_flash_erase_all(void);
void dsp_flash_erase_all_wait(void);
void dsp_boot_start(void);
void dsp_boot_check(void);
void dsp_flash_erase(void);
uint32_t dsp_flash_write(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3);

/* ir */
void ir_touch_int_init(void);
void ISR_ATTR isr_int1_touch(void);
void ISR_ATTR isr_cn_ir(void);
uint16_t ir_poll(void);
uint16_t ir_command(void);

/* source */
uint16_t ir_volume_repeat(void);
void fn_026fe0(void);
void fn_026fec(void);
uint16_t get_text_buffer_a(void);
uint16_t get_text_buffer_b(void);
void fn_027008(uint16_t arg0);
void fn_027012(uint16_t arg0);
void fn_02701a(uint16_t arg0);
void set_sound_volume(uint16_t arg0);
void source_select_by_priority(uint8_t source, uint16_t mode);
void enter_sleep_mode(void);
void enter_standby_mode(void);
void set_device_on(void);
void fn_02722c(void);
void fn_027232(void);
void fn_027238(void);
void led_set_noop(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3, uint16_t arg4, uint16_t arg5, uint16_t arg6, uint16_t arg7);
void set_status_led(uint16_t arg0);
void ui_set_page(uint8_t page);
void source_changed(void);
void module_command(uint8_t cmd, uint8_t count);
void fn_027832(void);
void source_changed_noop(void);
void cne_read_url(void);
void cne_write_url(void);
void module_wifi_reset(void);
void led_reset(void);
void fn_027898(void);
void set_device_name(uint16_t name);
void uart1_put_hex(uint16_t text, uint16_t value);

/* rtc_menu */
void menu_clock(void);
void menu_clock_summer_time_mode(void);
void menu_clock_time_zone(void);
void menu_clock_format(void);
void menu_clock_sync(void);
void rtc_get_time(void);
uint16_t time_zone_to_offset(uint8_t zone);
uint16_t time_zone_to_code(uint8_t zone);
uint16_t rtc_read_clock(void);

/* extflash */
void extflash_pins_init(void);
uint16_t extflash_xfer(uint8_t b);
void extflash_read_id(uint8_t arg0);
void extflash_read_jedec_id(void);
void extflash_read_to(uint16_t addr_lo, uint16_t addr_hi, uint16_t len_lo, uint16_t len_hi);
void extflash_read(uint16_t addr_lo, uint16_t addr_hi, uint16_t len_lo, uint16_t len_hi);
void extflash_program_page(uint16_t addr_lo, uint16_t addr_hi, uint16_t src);
void extflash_write_enable(void);
void extflash_write_disable(void);
void extflash_write_status(uint8_t status);
uint16_t extflash_read_status(void);
void extflash_erase_sector(uint16_t addr_lo, uint16_t addr_hi);
uint16_t extflash_is_busy(void);
void extflash_program(uint16_t addr_lo, uint16_t addr_hi, uint16_t src, uint16_t len);
uint32_t extflash_write(uint16_t addr_lo, uint16_t addr_hi, uint16_t src, uint16_t len);
void extflash_write_block(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3);
uint32_t extflash_verify(uint16_t addr_lo, uint16_t addr_hi, uint16_t ref, uint16_t len);
void settings_write(uint16_t arg0, uint16_t arg1, uint16_t arg2);
void settings_read(uint16_t arg0, uint16_t arg1);

/* timers */
void settings_append(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3);
void settings_load_last(uint16_t arg0, uint16_t arg1);
void timers_init(void);
void ISR_ATTR isr_timer4(void);
void ISR_ATTR isr_timer2(void);
void ISR_ATTR isr_timer3(void);
void module_reset(void);
void delay(uint16_t w0);
void delay_poll(uint16_t count);
void buffer_service(void);
void spi1_init_fast(void);
void spi1_put(uint16_t arg0);
void spi1_wait(void);
void fn_028f8c(void);
void fn_028f92(void);
void fn_028f98(void);

#endif
