#include "wifi.h"
#include "utilities.h"
#include "config.h"
#include "WiFiPan.h"
#include <stdlib.h>

/* wifi */
#define WP_AP_SSID              CRE_WP_AP_SSID
#define WP_AP_PASSWORD          CRE_WP_AP_PASSWORD
/* endpoint */
#define NVS_NAMESPACE_SERVER    CRE_NVS_NAMESPACE_SERVER
#define NVS_KEY_PROTOCOL        CRE_NVS_KEY_PROTOCOL
#define NVS_KEY_SERVERHOST      CRE_NVS_KEY_SERVERHOST
#define NVS_KEY_SERVERPORT      CRE_NVS_KEY_SERVERPORT
#define NVS_KEY_SERVERPATH      CRE_NVS_KEY_SERVERPATH
#define NVS_KEY_SERVERAUTH      CRE_NVS_KEY_SERVERAUTH

static const char *TAG = "[NETWORK][WIFI]";

typedef void (*wifi_cb_t)(void);

static wifi_cb_t  s_on_connected    = NULL;
static wifi_cb_t  s_on_disconnected = NULL;
static WiFiPan_t *s_wp              = NULL;

static void on_connected(void) {
    if (s_on_connected) {
        s_on_connected();
    }
}

static void on_disconnected(void) {
    if (s_on_disconnected) {
        s_on_disconnected();
    }
}

void wifi_set_connected_cb(void *cb) {
    s_on_connected = (wifi_cb_t)cb;
}

void wifi_set_disconnected_cb(void *cb) {
    s_on_disconnected = (wifi_cb_t)cb;
}

int wifi_init(void) {
    if (s_wp == NULL) {
        s_wp = WiFiPan_Create();
        if (s_wp == NULL) {
            return -1;
        }
    }

    if (WiFiPan_Init(s_wp) != WIFIPAN_OK) {
        return -1;
    }

    wifi_ap_config_t ap_cfg = {
        .ssid           = WP_AP_SSID,
        .password       = WP_AP_PASSWORD,
        .max_connection = 1,
        .authmode       = WIFI_AUTH_WPA2_PSK,
    };
    WiFiPan_SetApConfig(s_wp, &ap_cfg);
    WiFiPan_SetStaRetryNum(s_wp, 20);
    WiFiPan_SetConnectedCb(s_wp, on_connected);
    WiFiPan_SetDisconnectedCb(s_wp, on_disconnected);

    WiFiPan_Page_AddParam(s_wp, "protocol", "Protocol", "http,https,mqtt,mqtts", "mqtt",  "select",   true);
    WiFiPan_Page_AddParam(s_wp, "host",     "Host",     "e.g. 192.168.1.1",      "",      "text",     true);
    WiFiPan_Page_AddParam(s_wp, "port",     "Port",     "e.g. 1883",             "1883",  "number",   true);
    WiFiPan_Page_AddParam(s_wp, "path",     "Path",     "e.g. api/v1/telemetry", "",      "text",     false);
    WiFiPan_Page_AddParam(s_wp, "auth",     "Token",    "Device token",          "",      "password", false);

    return 0;
}

int wifi_start(void) {
    if (s_wp == NULL) {
        return -1;
    }
    return (WiFiPan_AutoConnect(s_wp) == WIFIPAN_OK) ? 0 : -1;
}

int wifi_config(void) {
    if (s_wp == NULL) {
        return -1;
    }

    WiFiPan_Status status;

    status = WiFiPan_Stop(s_wp);
    if (status != WIFIPAN_OK) {
        Utils_LogE(TAG, "Failed to stop WiFi in config mode.");
        return -1;
    }

    status = WiFiPan_ConfigViaAp(s_wp);
    if (status == WIFIPAN_TIMEOUT) {
        Utils_LogW(TAG, "Config mode timed out, back to AutoConnect mode.");
        return (WiFiPan_AutoConnect(s_wp) == WIFIPAN_OK) ? 0 : -1;
    } else if (status != WIFIPAN_OK) {
        Utils_LogE(TAG, "Failed to start config mode.");
        return -1;
    }

    if (Utils_NVS_Init() != UTILS_OK) {
        Utils_LogE(TAG, "Failed to initialize NVS.");
        return -1;
    }

    const char *protocol = WiFiPan_Page_GetParam(s_wp, "protocol");
    const char *host     = WiFiPan_Page_GetParam(s_wp, "host");
    const char *port     = WiFiPan_Page_GetParam(s_wp, "port");
    const char *path     = WiFiPan_Page_GetParam(s_wp, "path");
    const char *auth     = WiFiPan_Page_GetParam(s_wp, "auth");

    Utils_LogI(TAG, "GetParam: protocol=%s host=%s port=%s path=%s auth=%s",
        protocol ? protocol : "(null)", host ? host : "(null)",
        port ? port : "(null)", path ? path : "(null)", auth ? auth : "(null)");

    if (protocol != NULL) {
        Utils_Status st = Utils_NVS_WriteString(NVS_NAMESPACE_SERVER, NVS_KEY_PROTOCOL, protocol);
        Utils_LogI(TAG, "Write protocol: %s -> %s", protocol, (st == UTILS_OK) ? "OK" : "FAILED");
    }
    if (host != NULL && host[0] != '\0') {
        Utils_Status st = Utils_NVS_WriteString(NVS_NAMESPACE_SERVER, NVS_KEY_SERVERHOST, host);
        Utils_LogI(TAG, "Write host: %s -> %s", host, (st == UTILS_OK) ? "OK" : "FAILED");
    }
    if (port != NULL) {
        char *end;
        long val = strtol(port, &end, 10);
        if (end != port) {
            Utils_Status st = Utils_NVS_WriteInt(NVS_NAMESPACE_SERVER, NVS_KEY_SERVERPORT, (uint32_t)val);
            Utils_LogI(TAG, "Write port: %ld -> %s", val, (st == UTILS_OK) ? "OK" : "FAILED");
        }
    }
    if (path != NULL) {
        Utils_Status st = Utils_NVS_WriteString(NVS_NAMESPACE_SERVER, NVS_KEY_SERVERPATH, path);
        Utils_LogI(TAG, "Write path: %s -> %s", path, (st == UTILS_OK) ? "OK" : "FAILED");
    }
    if (auth != NULL) {
        Utils_Status st = Utils_NVS_WriteString(NVS_NAMESPACE_SERVER, NVS_KEY_SERVERAUTH, auth);
        Utils_LogI(TAG, "Write auth: %s -> %s", auth[0] ? "(set)" : "(empty)", (st == UTILS_OK) ? "OK" : "FAILED");
    }
    Utils_LogI(TAG, "Credentials saved to NVS.");

    return 0;
}

int wifi_stop(void) {
    if (s_wp == NULL) {
        return -1;
    }
    return (WiFiPan_Stop(s_wp) == WIFIPAN_OK) ? 0 : -1;
}
