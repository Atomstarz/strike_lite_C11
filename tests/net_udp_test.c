#define _POSIX_C_SOURCE 200809L
#include "Net/net_udp.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static void sleep_one_ms(void)
{
    const struct timespec delay = {0, 1000000L};
    (void)nanosleep(&delay, NULL);
}

int main(void)
{
    strike_net host = {0};
    strike_net client = {0};
    strike_net_state host_state;
    strike_net_state client_state;
    strike_net_event event;
    strike_net_event_list received;
    char error[256] = "";
    unsigned iteration;

    assert(strike_net_init(&host));
    assert(strike_net_init(&client));
    strike_net_state_default(&host_state);
    strike_net_state_default(&client_state);
    host_state.x = 11.25f;
    host_state.y = 1.0f;
    host_state.z = -4.5f;
    host_state.hp = 87.0f;
    host_state.phase = 1u;
    host_state.score_attack = 2u;

    assert(strike_net_host(&host, 0u, error, sizeof(error)));
    assert(strike_net_is_host(&host));
    assert(strike_net_local_port(&host) != 0u);
    {
        char address[64];
        (void)snprintf(address, sizeof(address), "127.0.0.1:%u",
                       (unsigned)strike_net_local_port(&host));
        assert(strike_net_join(&client, address, error, sizeof(error)));
    }
    assert(strike_net_active(&client));
    assert(!strike_net_is_host(&client));

    for (iteration = 0u; iteration < 500u; ++iteration) {
        strike_net_poll(&host, 0.016f, &host_state, &received);
        strike_net_poll(&client, 0.016f, &client_state, &received);
        if (strike_net_connected(&host) && strike_net_connected(&client)) break;
        sleep_one_ms();
    }
    assert(strike_net_connected(&host));
    assert(strike_net_connected(&client));
    assert(strike_net_consume_just_connected(&host));
    assert(strike_net_consume_just_connected(&client));

    client_state.x = -23.5f;
    client_state.yaw = 1.25f;
    client_state.hp = 42.0f;
    client_state.weapon_idx = 3u;
    strike_net_send_state_now(&client, &client_state);
    for (iteration = 0u; iteration < 50u; ++iteration) {
        strike_net_poll(&host, 0.016f, &host_state, &received);
        if (fabsf(strike_net_remote_state(&host)->x - client_state.x) < 0.001f) break;
        sleep_one_ms();
    }
    assert(fabsf(strike_net_remote_state(&host)->x - (-23.5f)) < 0.001f);
    assert(fabsf(strike_net_remote_state(&host)->yaw - 1.25f) < 0.001f);
    assert(strike_net_remote_state(&host)->weapon_idx == 3u);

    memset(&event, 0, sizeof(event));
    event.kind = 2u;
    event.flags = 1u;
    event.sound = 7u;
    event.weapon_idx = 4u;
    event.damage = 52.5f;
    event.armor_penetration = 0.8f;
    event.from_x = 1.0f; event.from_y = 2.0f; event.from_z = 3.0f;
    event.to_x = 4.0f; event.to_y = 5.0f; event.to_z = 6.0f;
    strike_net_send_event(&client, &event);

    received.count = 0u;
    for (iteration = 0u; iteration < 100u; ++iteration) {
        strike_net_poll(&host, 0.016f, &host_state, &received);
        if (received.count != 0u) break;
        sleep_one_ms();
    }
    assert(received.count == 1u);
    {
        strike_net_event_list client_events;
        strike_net_poll(&client, 0.016f, &client_state, &client_events);
    }
    assert(received.items[0].kind == 2u);
    assert(received.items[0].flags == 1u);
    assert(fabsf(received.items[0].damage - 52.5f) < 0.001f);
    assert(fabsf(received.items[0].to_z - 6.0f) < 0.001f);

    strike_net_close(&client);
    assert(!strike_net_active(&client));
    strike_net_poll(&host, 0.016f, &host_state, &received);
    strike_net_destroy(&client);
    strike_net_destroy(&host);

    {
        strike_net invalid = {0};
        assert(strike_net_init(&invalid));
        assert(!strike_net_join(&invalid, "bad@@address:port", error, sizeof(error)));
        assert(error[0] != '\0');
        strike_net_destroy(&invalid);
    }

    puts("net_udp_test: ok");
    return 0;
}
