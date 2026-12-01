#include "wifi_service.h"
#include "../config/config.h"
#include <Preferences.h>

extern "C" {
#include "lwip/etharp.h"
#include "lwip/netif.h"
}
#include "lwip/priv/tcpip_priv.h"

/***********************************************************************
 * Automatic fixed IP
 *
 * All boards run the same code. On its first start a board joins Wi-Fi
 * with DHCP, takes the first free address from staticIpFirst..staticIpLast
 * (checked with ARP), saves it in flash and restarts on it. Every later
 * start reuses the saved address, so the IP and HyLighter number stay
 * the same:  .201 -> HyLighter 1,  .202 -> HyLighter 2, ...
 * If the board later joins a different Wi-Fi network, it picks again.
 **********************************************************************/
static Preferences prefs;
static const char* PREFS_NS = "hylighter";

static uint32_t savedIP   = 0;
static uint32_t savedGW   = 0;
static uint32_t savedMask = 0;
static String   savedSSID;

static void show(const String& msg) {
  Serial.println(msg);
  display.println(msg);
  display.drawLogBuffer(0, 0);
  display.display();
}

void LoadBoardIdentity() {
  if (!useStaticIP) return;

  prefs.begin(PREFS_NS, false);
  hylighterNum = prefs.getUChar("num", 0);
  savedIP      = prefs.getUInt("ip", 0);
  savedGW      = prefs.getUInt("gw", 0);
  savedMask    = prefs.getUInt("mask", 0);
  savedSSID    = prefs.getString("ssid", "");
  prefs.end();

  if (savedIP == 0) hylighterNum = 0;
}

static void saveIdentity(uint8_t num, IPAddress ip, IPAddress gw, IPAddress mask) {
  prefs.begin(PREFS_NS, false);
  prefs.putUChar("num", num);
  prefs.putUInt("ip", (uint32_t)ip);
  prefs.putUInt("gw", (uint32_t)gw);
  prefs.putUInt("mask", (uint32_t)mask);
  prefs.putString("ssid", WiFi.SSID());
  prefs.end();
}

static void forgetIdentity() {
  prefs.begin(PREFS_NS, false);
  prefs.clear();
  prefs.end();
}

/* ---- ARP check: does any device on the Wi-Fi answer for an address? ---- */
struct ArpCall {
  struct tcpip_api_call_data call;  // must be first
  uint32_t ourIP;
  uint32_t target;
  bool     sendRequest;             // true: send request, false: look up reply
  bool     found;
};

// Runs inside the lwIP thread.
static err_t arpApi(struct tcpip_api_call_data* data) {
  ArpCall* c = (ArpCall*)data;
  struct netif* n;
  NETIF_FOREACH(n) {
    if (ip4_addr_get_u32(netif_ip4_addr(n)) != c->ourIP) continue;
    ip4_addr_t t;
    ip4_addr_set_u32(&t, c->target);
    if (c->sendRequest) return etharp_request(n, &t);
    struct eth_addr*   mac;
    const ip4_addr_t*  ip;
    c->found = etharp_find_addr(n, &t, &mac, &ip) >= 0;
    return ERR_OK;
  }
  return ERR_IF;
}

static bool addressInUse(IPAddress ip) {
  ArpCall c;
  c.ourIP  = (uint32_t)WiFi.localIP();
  c.target = (uint32_t)ip;
  c.found  = false;
  // Several tries: phones and other boards in power save can answer late.
  for (int attempt = 0; attempt < 4 && !c.found; attempt++) {
    c.sendRequest = true;
    tcpip_api_call(arpApi, &c.call);
    delay(300);
    c.sendRequest = false;
    tcpip_api_call(arpApi, &c.call);
  }
  return c.found;
}

// First start: take the first free address in the range, save it, restart on it.
static void claimFixedAddress() {
  IPAddress ip   = WiFi.localIP();
  IPAddress gw   = WiFi.gatewayIP();
  IPAddress mask = WiFi.subnetMask();

  if ((uint32_t)mask != (uint32_t)IPAddress(255, 255, 255, 0)) {
    show("Net not /24: DHCP");
    return;
  }

  show("Finding free IP...");
  for (int last = staticIpFirst; last <= staticIpLast; last++) {
    IPAddress candidate(ip[0], ip[1], ip[2], last);
    if (candidate == ip || !addressInUse(candidate)) {
      uint8_t num = last - staticIpFirst + 1;
      saveIdentity(num, candidate, gw, mask);
      show("Got #" + String(num) + " " + candidate.toString());
      delay(2000);
      ESP.restart();
    }
  }
  show("No free IP: DHCP");
}

/***********************************************************************
 * @brief  Sets up Wi-Fi using the AutoConnect library.
 *         - Launches the AP or tries to connect to known networks.
 *         - Sets up the HTTP update server.
 *         - Sets up an mDNS entry if successful.
 *
 * @return  true if Wi-Fi connected (or AP started), false otherwise.
 **********************************************************************/
bool WifiServiceSetup() {
  delay(1000);

  // Set up the HTTP Update server
  httpUpdater.setup(&webServer);

  // The AP name if no known Wi-Fi is found
  if (hylighterNum > 0) {
    portalConfig.apid = "HyLighter_" + String(hylighterNum);
  } else {
    portalConfig.apid = "HyLighter_new";
  }
  // Optional AP password (uncomment if desired):
  // portalConfig.psk = "12345678";

  // Join the Wi-Fi from config.cpp directly, with no setup from the phone.
  // If it isn't found, the board restarts and tries again (see below).
  // Leave ssid empty ("") in config.cpp to use the phone setup page instead.
  const bool useCodeWifi = strlen(ssid) > 0;
  if (useCodeWifi) {
    portalConfig.autoRise = false;   // don't open the HyLighter_ setup network
  }

  // Use the saved fixed IP. preserveIP is required: without it AutoConnect
  // replaces these values with the saved Wi-Fi login's settings (DHCP) on boot.
  if (savedIP != 0) {
    portalConfig.staip      = IPAddress(savedIP);
    portalConfig.staGateway = IPAddress(savedGW);
    portalConfig.staNetmask = IPAddress(savedMask);
    portalConfig.dns1       = IPAddress(savedGW);
    portalConfig.preserveIP = true;
  }

  // Configure the AutoConnect portal
  portal.config(portalConfig);

  // Load the custom JSON page from 'HELLO_PAGE'
  helloPage.load(HELLO_PAGE);

  // Attach any custom pages to the portal
  portal.join({ helloPage, updatePage });

  // Callback for form submissions at /echo
  portal.on("/echo", [](AutoConnectAux& aux, PageArgument& args) {
    String val = args.arg("input1");  // user input for dimming mode
    dimming_mode = val.toInt();

    // Reflect the input on the 'echo' text element
    AutoConnectText& ac_echo = aux.getElement<AutoConnectText>("echo");
    ac_echo.value = val;

    return String();
  });

  // Attempt to connect (config.cpp Wi-Fi, or saved Wi-Fi + setup portal)
  bool connected = useCodeWifi ? portal.begin(ssid, password) : portal.begin();
  if (connected) {
    if (useStaticIP) {
      if (savedIP == 0) {
        claimFixedAddress();              // restarts the board if it got one
      } else if (savedSSID.length() > 0 && WiFi.SSID() != savedSSID) {
        show("New Wi-Fi: new IP");        // moved to another network
        forgetIdentity();
        delay(2000);
        ESP.restart();
      }
    }

    Serial.print("Connected! IP: ");
    Serial.println(WiFi.localIP());
    display.println("Wi-Fi: " + WiFi.localIP().toString());
    if (hylighterNum > 0) {
      display.println("HyLighter #" + String(hylighterNum));
    }
    display.drawLogBuffer(0,0);
    display.display();

    wifiConnected = true;

    // Optionally start mDNS
    if (MDNS.begin("esp-webupdate")) {
      MDNS.addService("http", "tcp", 80);
    }
  } else {
    if (useCodeWifi) {
      // Wi-Fi not found (router off or out of range): keep trying.
      show("No Wi-Fi: " + String(ssid));
      show("Retry in 10 s");
      delay(10000);
      ESP.restart();
    }
    Serial.println("AutoConnect failed or timed out.");
    display.println("AutoConnect failed.");
    display.drawLogBuffer(0,0);
    display.display();
    wifiConnected = false;
  }

  return wifiConnected;
}
