#ifndef STRIKE_NET_UDP_H
#define STRIKE_NET_UDP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Linux/POSIX UDP transport compatible with Strike Lite Net1v1 protocol v2. */
#define STRIKE_NET_MAX_EVENTS_PER_POLL 32

typedef struct strike_net_state {
    float x, y, z;
    float yaw, pitch;
    float hp, armor;
    uint8_t flags; /* bit0 alive, bit1 rifle, bit2 crouching, bit3 scoped */
    uint8_t weapon_idx;
    uint8_t round_no;
    uint8_t phase; /* 0 freeze, 1 live, 2 round end */
    float phase_t, round_time;
    uint8_t score_attack, score_defend;
    uint8_t round_winner, match_winner;
    uint8_t rounds_to_win;
    uint8_t connected;
    uint32_t round_generation;
    uint8_t map_id;
    uint8_t reward_percent;
    uint8_t start_money_100;
} strike_net_state;

typedef struct strike_net_event {
    uint32_t id;
    uint8_t kind; /* 1 shot visual, 2 hit damage, 3 rematch request */
    uint8_t flags; /* bit0 head, bit1 wallbang, bit2 melee */
    uint8_t sound;
    uint8_t weapon_idx;
    float damage, armor_penetration;
    float from_x, from_y, from_z;
    float to_x, to_y, to_z;
} strike_net_event;

typedef struct strike_net_event_list {
    strike_net_event items[STRIKE_NET_MAX_EVENTS_PER_POLL];
    size_t count;
} strike_net_event_list;

typedef struct strike_net {
    void *implementation;
} strike_net;

void strike_net_state_default(strike_net_state *state);
bool strike_net_init(strike_net *net);
void strike_net_destroy(strike_net *net);
bool strike_net_host(strike_net *net, uint16_t port, char *error, size_t error_capacity);
bool strike_net_join(strike_net *net, const char *host_port, char *error, size_t error_capacity);
void strike_net_close(strike_net *net);
void strike_net_poll(strike_net *net, float dt, const strike_net_state *local_state,
                     strike_net_event_list *out_events);
void strike_net_send_state_now(strike_net *net, const strike_net_state *local_state);
void strike_net_send_event(strike_net *net, const strike_net_event *event);

bool strike_net_active(const strike_net *net);
bool strike_net_is_host(const strike_net *net);
bool strike_net_connected(const strike_net *net);
bool strike_net_timed_out(const strike_net *net);
bool strike_net_consume_just_connected(strike_net *net);
int strike_net_ping_ms(const strike_net *net);
uint16_t strike_net_local_port(const strike_net *net);
const strike_net_state *strike_net_remote_state(const strike_net *net);

#ifdef __cplusplus
}
#endif
#endif
