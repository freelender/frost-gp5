/* The questions a computer can ask the media drivers over USB or Bluetooth
 * (firmware/controller/media_io.c), with every
 * --bt-own and --ble-beside question in. tests/test_frost_btc.py makes the two driver headers it
 * needs. */
#define FROST_USB_AUDIO
#define FROST_BT_OWN
#define FROST_BLE_BESIDE
#include "firmware/controller/media_io.c"
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
struct media_query_ble ble;
struct frost_btc_quiet frost_btc_quiet;
struct frost_bt_share_count frost_bt_share_count;
volatile uint32_t bt_cht[48];
unsigned frost_bt_trim;
unsigned frost_bt_trim_boot;
unsigned frost_bt_trim_src;
unsigned frost_bt_trim_raw;
uint8_t frost_ble_upd_result;
uint8_t frost_ble_upd_retry;
uint8_t frost_btc_slots = 5;
static int asked;
static int changed;
unsigned frost_btc_report(uint8_t *p, unsigned max, unsigned page)
{
    (void)p;
    (void)max;
    asked = (int)page;
    return 72;
}
void frost_btc_request(int on)
{
    (void)on;
    changed++;
}
void frost_btc_pair(int on)
{
    (void)on;
    changed++;
}
API int query_page(void)
{
    return asked;
}
API int query_changed(void)
{
    return changed + (frost_btc_slots != 5u);
}
API unsigned query(const uint8_t *q, unsigned n, uint8_t *p)
{
    asked = -1;
    return q[1] == 0x5Bu ? fw_media_host(q, n, p, 72) : 0;
}
