#include "config.h"

/***********************************************************************
 *                       GLOBAL VARIABLE DEFINITIONS
 **********************************************************************/
// Wi-Fi every HyLighter joins by itself (no phone setup needed).
// The name and password live in secrets.h, which is not in git.
// Copy secrets.example.h to secrets.h and fill it in. Without secrets.h
// (or with an empty WIFI_SSID) the board uses the phone setup page instead.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif
const char* ssid     = WIFI_SSID;
const char* password = WIFI_PASSWORD;

// Automatic fixed IP. Same code on every board: on its first start each board
// takes the first free address from .201 to .250 on your Wi-Fi and keeps it.
//   192.168.0.201 = HyLighter 1, 192.168.0.202 = HyLighter 2, ...
// Keep this range outside the router's DHCP range. useStaticIP = false -> plain DHCP.
const bool    useStaticIP   = true;
const uint8_t staticIpFirst = 201;
const uint8_t staticIpLast  = 250;

// HyLighter number, set automatically (0 = not assigned yet)
uint8_t hylighterNum = 0;

// Universe for Art-Net
const int Universe   = 0;

// DMX / Art-Net flags
bool slotZero        = true;
int  startSlot       = 0;
bool new_dmx         = false;
bool new_artnet      = false;
bool new_data        = false;

// Wi-Fi & networking
bool            wifiConnected = false;
WebServer       webServer;
AutoConnect     portal(webServer);
AutoConnectConfig portalConfig;
HTTPUpdateServer httpUpdater;
AutoConnectAux  updatePage("/update", "UPDATE");
AutoConnectAux  helloPage;

// Artnet
String         nodeName = "ESP32 Art-Net ";
ArtnetnodeWifi artnetnode;

// LED data arrays
unsigned long dmx_led_8bit_data[NUM_LEDS + 1]    = {0};
unsigned long artnet_led_8bit_data[NUM_LEDS + 1] = {0};
unsigned long led_8bit_data[NUM_LEDS + 1]        = {0};
unsigned long led_duty[NUM_LEDS]                 = {0};
unsigned long stringCount[NUM_LEDS]              = {3,4,4,4,4,3,3,3,3,3};

// Dimming
int   dimming_mode = 1;  // 1 => linear
float curr         = 0.0;

// Safety cap for the whole lamp: the 10 channels together may use at most this
// share of their combined full power at any moment (0.10 = 10%).
// One channel alone can reach 100%; with several on, all are scaled down evenly.
const float maxTotalPower = 0.10f;

// Timers
unsigned long previousMillis = 0;
unsigned long currentMillis  = 0;
unsigned long lag            = 0;
unsigned long maxlag         = 0;

// Custom JSON pages for AutoConnect (example)
const char HELLO_PAGE[] PROGMEM = R"raw(
[
  {
    "title":"HyLighter Parameter",
    "uri":"/param",
    "menu":true,
    "element":[
      { "name":"input1", "type":"ACInput", "label":"Dimming mode" },
      { "name":"input2", "type":"ACInput", "label":"Starting slot (unused)" },
      { "name":"send",   "type":"ACSubmit", "value":"Send", "uri":"/echo" }
    ]
  },
  {
    "title":"Echo",
    "uri":"/echo",
    "menu":false,
    "element":[
      { "name":"echo", "type":"ACText" }
    ]
  }
]
)raw";
