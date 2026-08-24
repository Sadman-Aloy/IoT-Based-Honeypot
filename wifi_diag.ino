/*=================================================================
  WIFI DIAGNOSTIC  -  run this BEFORE debugging the honeypot
  -----------------------------------------------------------------
  1. Scans and lists every 2.4 GHz network it can hear, with signal
     strength and encryption type.
  2. Attempts to connect and prints the exact disconnect REASON CODE
     from the ESP32 radio, which identifies the fault precisely.

  No TFT. Serial Monitor at 115200 only.
=================================================================*/

#include <WiFi.h>

const char *SSID_NAME = "YOUR_WIFI_NAME";       // <-- exact, case sensitive
const char *SSID_PASS = "YOUR_WIFI_PASSWORD";

const char *reasonText(uint8_t r) {
  switch (r) {
    case 1:   return "UNSPECIFIED";
    case 2:   return "AUTH_EXPIRE - router dropped the auth";
    case 4:   return "ASSOC_EXPIRE";
    case 5:   return "ASSOC_TOOMANY - router client limit reached";
    case 8:   return "ASSOC_LEAVE";
    case 15:  return "4WAY_HANDSHAKE_TIMEOUT -> WRONG PASSWORD (usually)";
    case 23:  return "802_1X_AUTH_FAILED";
    case 39:  return "TIMEOUT";
    case 201: return "NO_AP_FOUND -> wrong SSID, 5GHz-only, or out of range";
    case 202: return "AUTH_FAIL -> WRONG PASSWORD";
    case 203: return "ASSOC_FAIL";
    case 204: return "HANDSHAKE_TIMEOUT";
    default:  return "(see esp_wifi_types.h)";
  }
}

void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    uint8_t r = info.wifi_sta_disconnected.reason;
#else
    uint8_t r = info.disconnected.reason;
#endif
    Serial.printf("\n>>> DISCONNECT reason %u : %s\n", r, reasonText(r));
  }
}

void scan() {
  Serial.println("\n--- scanning 2.4 GHz ---");
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  int n = WiFi.scanNetworks(false, true);   // include hidden
  if (n <= 0) {
    Serial.println("NO networks found at all. Antenna or power problem.");
    return;
  }
  Serial.printf("%d networks:\n", n);
  Serial.println("  RSSI  CH  ENC          SSID");
  bool found = false;
  for (int i = 0; i < n; i++) {
    const char *enc;
    switch (WiFi.encryptionType(i)) {
      case WIFI_AUTH_OPEN:            enc = "OPEN       "; break;
      case WIFI_AUTH_WEP:             enc = "WEP        "; break;
      case WIFI_AUTH_WPA_PSK:         enc = "WPA        "; break;
      case WIFI_AUTH_WPA2_PSK:        enc = "WPA2       "; break;
      case WIFI_AUTH_WPA_WPA2_PSK:    enc = "WPA/WPA2   "; break;
      case WIFI_AUTH_WPA3_PSK:        enc = "WPA3 <-!   "; break;
      case WIFI_AUTH_WPA2_WPA3_PSK:   enc = "WPA2/WPA3  "; break;
      default:                        enc = "?          "; break;
    }
    String s = WiFi.SSID(i);
    if (s.length() == 0) s = "(hidden)";
    bool match = (s == SSID_NAME);
    if (match) found = true;
    Serial.printf("%s %4d  %2d  %s %s\n", match ? ">>" : "  ",
                  WiFi.RSSI(i), WiFi.channel(i), enc, s.c_str());
  }
  Serial.println("---");
  if (found) Serial.println("Target SSID IS visible (marked >> above).");
  else       Serial.printf("Target SSID '%s' NOT visible on 2.4 GHz.\n", SSID_NAME);
  Serial.println("Anything marked WPA3-only will not connect on older cores.");
  Serial.println("Note: 5 GHz networks NEVER appear here - the ESP32 cannot see them.");
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("\n\n===== ESP32 WIFI DIAGNOSTIC =====");
  Serial.printf("Core version : %d.%d.%d\n",
                ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR,
                ESP_ARDUINO_VERSION_PATCH);
  Serial.printf("MAC address  : %s\n", WiFi.macAddress().c_str());
  Serial.printf("SSID length  : %d chars\n", strlen(SSID_NAME));
  Serial.printf("Pass length  : %d chars\n", strlen(SSID_PASS));
  if (strcmp(SSID_NAME, "YOUR_WIFI_NAME") == 0)
    Serial.println("!!! YOU DID NOT EDIT THE SSID IN THIS FILE !!!");

  scan();

  Serial.printf("\n--- connecting to '%s' ---\n", SSID_NAME);
  WiFi.onEvent(onWiFiEvent);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(SSID_NAME, SSID_PASS);

  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 30000) {
    delay(500);
    Serial.print('.');
  }

  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("*** CONNECTED ***");
    Serial.printf("IP      : %s\n", WiFi.localIP().toString().c_str());
    Serial.printf("Gateway : %s\n", WiFi.gatewayIP().toString().c_str());
    Serial.printf("RSSI    : %d dBm  (weaker than -75 is unreliable)\n", WiFi.RSSI());
    Serial.printf("Channel : %d\n", WiFi.channel());
  } else {
    Serial.printf("FAILED. WiFi.status() = %d\n", WiFi.status());
    Serial.println("status 1 = NO_SSID_AVAIL, 4 = CONNECT_FAILED, 6 = DISCONNECTED");
    Serial.println("Read the DISCONNECT reason printed above - that is the answer.");
  }
}

void loop() {
  delay(10000);
  Serial.printf("status=%d  RSSI=%d\n", WiFi.status(), WiFi.RSSI());
}
