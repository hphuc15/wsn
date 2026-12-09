# network
idf_component_register(
    SRCS
        "network.c"
            "wifi/wifi.c"
            "transport/transport.c"
            "transport/http/http.c"
            "transport/mqtt/mqtt.c"

    INCLUDE_DIRS
        "."
            "wifi"
            "transport"
            "transport/http"
            "transport/mqtt"

    REQUIRES
        utilities config
        hphuc15__wifipan
        esp_http_client mbedtls
        mqtt
)