#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "social.h"

typedef struct {
    uint8_t source[6];
    social_packet_t packet;
} social_service_event_t;

esp_err_t social_service_start(void);
void social_service_stop(void);
bool social_service_active(void);
bool social_service_get_mac(uint8_t mac[6]);
uint32_t social_service_device_id(void);
esp_err_t social_service_send(const uint8_t destination[6],
                              const social_packet_t *packet);
bool social_service_receive(social_service_event_t *event);
void social_service_keepalive_radio(void);
