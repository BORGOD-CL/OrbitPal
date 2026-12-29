#include "watch_profile.h"
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ESPmDNS.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include "wifi_transport.h"
#include "frame_parse.h"
#include "wifi_boot_policy.h"

static char token_[40] = {0};
static WiFiManager wm;
static WiFiManagerParameter* tpPtr = nullptr;

void WifiTransport::begin() {
    Preferences p;
    p.begin("qwcfg", true);
    String t = p.getString("token", "");
    p.end();
    strncpy(token_, t.c_str(), sizeof(token_) - 1);
    static WiFiManagerParameter tp("token", "Bridge token", token_, 36);
    tpPtr = &tp;
    wm.addParameter(&tp);
    wm.setConnectTimeout(10);             // 规格①：连接超时 10s
    wm.setConfigPortalBlocking(false);    // 规格③：门户非阻塞
    // 规格②：无已存凭据跳过 autoConnect，不启门户 → begin 零阻塞
    WifiBootDecision d = wifiBootDecide(wm.getWiFiIsSaved(), false);
    configured_ = d.attempt_connect;
    if (configured_) WiFi.begin();        // 非阻塞，用已存凭据
}

void WifiTransport::startPortal() {
    portal_ = true;
    wm.startConfigPortal(WATCH_NAME "Watch-Setup");  // 非阻塞模式立即返回
}

void WifiTransport::processPortal() {
    if (!portal_) return;
    wm.process();
    if (!wm.getConfigPortalActive()) {
        portal_ = false;
        Preferences pw;
        pw.begin("qwcfg", false);
        pw.putString("token", tpPtr ? tpPtr->getValue() : "");
        pw.end();
        strncpy(token_, tpPtr ? tpPtr->getValue() : "", sizeof(token_) - 1);
        configured_ = wm.getWiFiIsSaved();
    }
}

bool WifiTransport::portalActive() { return portal_; }
bool WifiTransport::configured() { return configured_; }

bool WifiTransport::poll(Frame& out) {
    uint32_t now = millis();
    if (WiFi.status() != WL_CONNECTED) {
        // 规格④：有凭据连接失败退避重试，绝不进门户
        if (configured_ && now >= next_ms_) {
            WiFi.begin();
            next_ms_ = now + backoff_;
            backoff_ = backoff_ == 5000 ? 10000 : 30000;
        }
        return false;
    }
    if (!mdns_) { MDNS.begin(WATCH_KEY "-watch"); mdns_ = true; }
    if (now < next_ms_) return false;
    HTTPClient http;
    http.begin("http://" WATCH_KEY "-watch.local:18787/api/state");
    http.addHeader("X-Token", token_);
    http.setTimeout(3000);
    int code = http.GET();
    bool got = false;
    if (code == 200) {
        String body = http.getString();
        if (body.length() < sizeof(line_)) {
            strncpy(line_, body.c_str(), sizeof(line_) - 1);
            line_[sizeof(line_) - 1] = 0;
            Frame f = parseFrame(line_);
            if (f.valid) { out = f; got = true; }
        }
    }
    http.end();
    if (got) {
        fails_ = 0;
        backoff_ = 5000;
        next_ms_ = now + 5000;
        return true;
    }
    if (++fails_ >= 3) backoff_ = backoff_ == 5000 ? 10000 : 30000;
    next_ms_ = now + backoff_;
    return false;
}
