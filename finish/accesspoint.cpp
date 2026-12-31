#include "accesspoint.h"

#include <WiFi.h>
#include <Arduino.h>

const char *ssid = "time-control";
const char *password = "time-control";

// Apple devices switch to channel 6 again and again for AirDrop (AWDL). On the default channel 1 a Mac lost
// 30-50 % of its pings to this access point; on channel 6 it does not have to leave the channel.
#define AP_CHANNEL 6

IPAddress local_IP(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

AccessPoint::AccessPoint() {}
AccessPoint::~AccessPoint() {}

void AccessPoint::init() {

  WiFi.mode(WIFI_AP);

  if (!WiFi.softAPConfig(local_IP, gateway, subnet)) {
    Serial.println("error at AP configuration!");
  }

  if (WiFi.softAP(ssid, password, AP_CHANNEL)) {

    Serial.println("Access Point started!");
    Serial.print("IP-Adresse: ");
    Serial.println(WiFi.softAPIP());

  } else {
    Serial.println("error AP-Startup!");
  }
}
