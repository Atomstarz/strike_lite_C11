#define _POSIX_C_SOURCE 200809L
#include "Net/net_udp.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define NET_PROTO_VERSION 2u
#define NET_PACKET_CAPACITY 160u
#define NET_PENDING_CAPACITY 32u
#define NET_SEEN_CAPACITY 128u
#define NET_RECEIVE_LIMIT 128
#define NET_TIMEOUT_SECONDS 6.0f
#define NET_STATE_INTERVAL 0.016f
#define NET_HELLO_INTERVAL 0.25f
#define NET_EVENT_RETRY_INTERVAL 0.06f
#define NET_EVENT_MAX_RETRIES 40

static const uint8_t NET_MAGIC[4] = {'S', 'L', 'M', 'P'};

typedef enum net_packet_type {
    NET_PACKET_HELLO = 1,
    NET_PACKET_STATE = 3,
    NET_PACKET_EVENT = 4,
    NET_PACKET_ACK = 5,
    NET_PACKET_BYE = 6
} net_packet_type;

typedef struct net_writer {
    uint8_t data[NET_PACKET_CAPACITY];
    size_t position;
    bool ok;
} net_writer;

typedef struct net_reader {
    const uint8_t *data;
    size_t length;
    size_t position;
    bool ok;
} net_reader;

typedef struct net_pending_event {
    strike_net_event event;
    float timer;
    unsigned retries;
} net_pending_event;

typedef struct net_impl {
    int socket_fd;
    struct sockaddr_in peer;
    struct sockaddr_in local;
    bool active;
    bool host;
    bool has_peer;
    bool connected;
    bool timed_out;
    bool just_connected;
    uint32_t session_id;
    uint32_t peer_session;
    uint32_t next_event_id;
    uint32_t last_peer_ms;
    float send_timer;
    float hello_timer;
    float since_receive;
    float smooth_ping;
    strike_net_state remote;
    net_pending_event pending[NET_PENDING_CAPACITY];
    size_t pending_count;
    uint32_t seen[NET_SEEN_CAPACITY];
    size_t seen_count;
    size_t seen_next;
} net_impl;

static uint32_t net_now_ms(void)
{
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0) return 0u;
    return (uint32_t)((uint64_t)value.tv_sec * UINT64_C(1000) +
                      (uint64_t)value.tv_nsec / UINT64_C(1000000));
}

static void set_error(char *buffer, size_t capacity, const char *message)
{
    if (buffer == NULL || capacity == 0u) return;
    (void)snprintf(buffer, capacity, "%s", message != NULL ? message : "Network error");
}

static void writer_init(net_writer *writer, net_packet_type type)
{
    memcpy(writer->data, NET_MAGIC, sizeof(NET_MAGIC));
    writer->position = 4u;
    writer->ok = true;
    writer->data[writer->position++] = (uint8_t)NET_PROTO_VERSION;
    writer->data[writer->position++] = (uint8_t)type;
}

static void writer_u8(net_writer *writer, uint8_t value)
{
    if (!writer->ok || writer->position + 1u > sizeof(writer->data)) {
        writer->ok = false;
        return;
    }
    writer->data[writer->position++] = value;
}

static void writer_u32(net_writer *writer, uint32_t value)
{
    if (!writer->ok || writer->position + sizeof(value) > sizeof(writer->data)) {
        writer->ok = false;
        return;
    }
    memcpy(writer->data + writer->position, &value, sizeof(value));
    writer->position += sizeof(value);
}

static void writer_f32(net_writer *writer, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    writer_u32(writer, bits);
}

static bool reader_has(const net_reader *reader, size_t count)
{
    return reader->ok && count <= reader->length - reader->position;
}

static uint8_t reader_u8(net_reader *reader)
{
    if (!reader_has(reader, 1u)) {
        reader->ok = false;
        return 0u;
    }
    return reader->data[reader->position++];
}

static uint32_t reader_u32(net_reader *reader)
{
    uint32_t value = 0u;
    if (!reader_has(reader, sizeof(value))) {
        reader->ok = false;
        return 0u;
    }
    memcpy(&value, reader->data + reader->position, sizeof(value));
    reader->position += sizeof(value);
    return value;
}

static float reader_f32(net_reader *reader)
{
    const uint32_t bits = reader_u32(reader);
    float value;
    memcpy(&value, &bits, sizeof(value));
    if (!isfinite(value)) reader->ok = false;
    return value;
}

static void write_state(net_writer *writer, const strike_net_state *state,
                        uint32_t send_time, uint32_t echo_time)
{
    writer_init(writer, NET_PACKET_STATE);
    writer_u32(writer, send_time);
    writer_u32(writer, echo_time);
    writer_f32(writer, state->x); writer_f32(writer, state->y); writer_f32(writer, state->z);
    writer_f32(writer, state->yaw); writer_f32(writer, state->pitch);
    writer_f32(writer, state->hp); writer_f32(writer, state->armor);
    writer_f32(writer, state->phase_t); writer_f32(writer, state->round_time);
    writer_u8(writer, state->flags); writer_u8(writer, state->weapon_idx);
    writer_u8(writer, state->round_no); writer_u8(writer, state->phase);
    writer_u8(writer, state->score_attack); writer_u8(writer, state->score_defend);
    writer_u8(writer, state->round_winner); writer_u8(writer, state->match_winner);
    writer_u8(writer, state->rounds_to_win); writer_u8(writer, state->connected);
    writer_u32(writer, state->round_generation);
    writer_u8(writer, state->map_id); writer_u8(writer, state->reward_percent);
    writer_u8(writer, state->start_money_100);
}

static bool read_state(net_reader *reader, strike_net_state *state,
                       uint32_t *send_time, uint32_t *echo_time)
{
    const size_t expected = 8u + 9u * 4u + 10u + 4u + 3u;
    if (!reader_has(reader, expected)) return false;
    *send_time = reader_u32(reader);
    *echo_time = reader_u32(reader);
    state->x = reader_f32(reader); state->y = reader_f32(reader); state->z = reader_f32(reader);
    state->yaw = reader_f32(reader); state->pitch = reader_f32(reader);
    state->hp = reader_f32(reader); state->armor = reader_f32(reader);
    state->phase_t = reader_f32(reader); state->round_time = reader_f32(reader);
    state->flags = reader_u8(reader); state->weapon_idx = reader_u8(reader);
    state->round_no = reader_u8(reader); state->phase = reader_u8(reader);
    state->score_attack = reader_u8(reader); state->score_defend = reader_u8(reader);
    state->round_winner = reader_u8(reader); state->match_winner = reader_u8(reader);
    state->rounds_to_win = reader_u8(reader); state->connected = reader_u8(reader);
    state->round_generation = reader_u32(reader);
    state->map_id = reader_u8(reader); state->reward_percent = reader_u8(reader);
    state->start_money_100 = reader_u8(reader);
    return reader->ok;
}

static void write_event(net_writer *writer, const strike_net_event *event)
{
    writer_init(writer, NET_PACKET_EVENT);
    writer_u32(writer, event->id);
    writer_u8(writer, event->kind); writer_u8(writer, event->flags);
    writer_u8(writer, event->sound); writer_u8(writer, event->weapon_idx);
    writer_f32(writer, event->damage); writer_f32(writer, event->armor_penetration);
    writer_f32(writer, event->from_x); writer_f32(writer, event->from_y);
    writer_f32(writer, event->from_z); writer_f32(writer, event->to_x);
    writer_f32(writer, event->to_y); writer_f32(writer, event->to_z);
}

static bool read_event(net_reader *reader, strike_net_event *event)
{
    if (!reader_has(reader, 4u + 4u + 8u * 4u)) return false;
    event->id = reader_u32(reader);
    event->kind = reader_u8(reader); event->flags = reader_u8(reader);
    event->sound = reader_u8(reader); event->weapon_idx = reader_u8(reader);
    event->damage = reader_f32(reader); event->armor_penetration = reader_f32(reader);
    event->from_x = reader_f32(reader); event->from_y = reader_f32(reader);
    event->from_z = reader_f32(reader); event->to_x = reader_f32(reader);
    event->to_y = reader_f32(reader); event->to_z = reader_f32(reader);
    return reader->ok;
}

static void send_raw(net_impl *impl, const uint8_t *data, size_t length,
                     const struct sockaddr_in *address)
{
    if (impl == NULL || impl->socket_fd < 0 || address == NULL) return;
    (void)sendto(impl->socket_fd, data, length, 0,
                 (const struct sockaddr *)address, (socklen_t)sizeof(*address));
}

static void send_hello(net_impl *impl)
{
    net_writer writer;
    if (impl == NULL || !impl->has_peer) return;
    writer_init(&writer, NET_PACKET_HELLO);
    writer_u32(&writer, impl->session_id);
    writer_u32(&writer, net_now_ms());
    send_raw(impl, writer.data, writer.position, &impl->peer);
}

static void send_ack(net_impl *impl, uint32_t id, const struct sockaddr_in *to)
{
    net_writer writer;
    writer_init(&writer, NET_PACKET_ACK);
    writer_u32(&writer, id);
    send_raw(impl, writer.data, writer.position, to);
}

static void send_state(net_impl *impl, const strike_net_state *state)
{
    net_writer writer;
    if (impl == NULL || state == NULL || !impl->has_peer) return;
    write_state(&writer, state, net_now_ms(), impl->last_peer_ms);
    if (writer.ok) send_raw(impl, writer.data, writer.position, &impl->peer);
}

static void remember_event_id(net_impl *impl, uint32_t id)
{
    size_t i;
    for (i = 0u; i < impl->seen_count; ++i) {
        if (impl->seen[i] == id) return;
    }
    impl->seen[impl->seen_next] = id;
    impl->seen_next = (impl->seen_next + 1u) % NET_SEEN_CAPACITY;
    if (impl->seen_count < NET_SEEN_CAPACITY) ++impl->seen_count;
}

static bool has_seen_event(const net_impl *impl, uint32_t id)
{
    size_t i;
    for (i = 0u; i < impl->seen_count; ++i)
        if (impl->seen[i] == id) return true;
    return false;
}

static void impl_close(net_impl *impl)
{
    if (impl == NULL) return;
    if (impl->active && impl->has_peer && impl->socket_fd >= 0) {
        net_writer writer;
        writer_init(&writer, NET_PACKET_BYE);
        send_raw(impl, writer.data, writer.position, &impl->peer);
        send_raw(impl, writer.data, writer.position, &impl->peer);
    }
    if (impl->socket_fd >= 0) (void)close(impl->socket_fd);
    impl->socket_fd = -1;
    memset(&impl->peer, 0, sizeof(impl->peer));
    memset(&impl->local, 0, sizeof(impl->local));
    impl->active = false; impl->host = false; impl->has_peer = false;
    impl->connected = false; impl->timed_out = false; impl->just_connected = false;
    impl->session_id = 0u; impl->peer_session = 0u; impl->next_event_id = 0u;
    impl->last_peer_ms = 0u; impl->send_timer = 0.0f; impl->hello_timer = 0.0f;
    impl->since_receive = 0.0f; impl->smooth_ping = 0.0f;
    impl->pending_count = 0u; impl->seen_count = 0u; impl->seen_next = 0u;
    memset(&impl->remote, 0, sizeof(impl->remote));
}

static bool make_nonblocking(int socket_fd)
{
    const int flags = fcntl(socket_fd, F_GETFL, 0);
    return flags >= 0 && fcntl(socket_fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

static uint32_t make_session_id(void)
{
    uint32_t value = net_now_ms() ^ ((uint32_t)getpid() * UINT32_C(0x9E3779B9));
    if (value == 0u) value = 1u;
    return value;
}

static bool open_udp_socket(net_impl *impl, const struct sockaddr_in *bind_address,
                            char *error, size_t error_capacity)
{
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    int reuse = 1;
    if (fd < 0) {
        set_error(error, error_capacity, "Failed to create UDP socket");
        return false;
    }
    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    if (bind(fd, (const struct sockaddr *)bind_address, (socklen_t)sizeof(*bind_address)) != 0) {
        char message[128];
        (void)snprintf(message, sizeof(message), "Cannot bind UDP port %u: %s",
                       (unsigned)ntohs(bind_address->sin_port), strerror(errno));
        set_error(error, error_capacity, message);
        (void)close(fd);
        return false;
    }
    if (!make_nonblocking(fd)) {
        set_error(error, error_capacity, "Cannot set UDP socket to non-blocking mode");
        (void)close(fd);
        return false;
    }
    impl->socket_fd = fd;
    {
        socklen_t local_length = (socklen_t)sizeof(impl->local);
        if (getsockname(fd, (struct sockaddr *)&impl->local, &local_length) != 0)
            memset(&impl->local, 0, sizeof(impl->local));
    }
    return true;
}

static bool parse_host_port(const char *input, char *host, size_t host_capacity,
                            char *port, size_t port_capacity)
{
    const char *start;
    const char *end;
    const char *colon;
    size_t host_len;
    const char *p;
    unsigned long port_number = 27015ul;
    char *parse_end = NULL;
    if (input == NULL || host == NULL || port == NULL || host_capacity == 0u || port_capacity == 0u)
        return false;
    start = input;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') ++start;
    end = start + strlen(start);
    while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) --end;
    if ((size_t)(end - start) >= 6u && memcmp(start, "udp://", 6u) == 0) start += 6;
    else if ((size_t)(end - start) >= 6u && memcmp(start, "tcp://", 6u) == 0) start += 6;
    colon = NULL;
    for (p = start; p < end; ++p) if (*p == ':') colon = p;
    if (colon == NULL) colon = end;
    host_len = (size_t)(colon - start);
    if (host_len == 0u || host_len >= host_capacity) return false;
    memcpy(host, start, host_len);
    host[host_len] = '\0';
    if (colon != end) {
        const size_t port_len = (size_t)(end - colon - 1);
        if (port_len == 0u || port_len >= port_capacity) return false;
        memcpy(port, colon + 1, port_len);
        port[port_len] = '\0';
        for (p = port; *p != '\0'; ++p) if (*p < '0' || *p > '9') return false;
        port_number = strtoul(port, &parse_end, 10);
        if (parse_end == port || *parse_end != '\0' || port_number < 1ul || port_number > 65535ul)
            return false;
    } else {
        (void)snprintf(port, port_capacity, "%u", 27015u);
    }
    return true;
}

void strike_net_state_default(strike_net_state *state)
{
    if (state == NULL) return;
    memset(state, 0, sizeof(*state));
    state->hp = 100.0f;
    state->round_winner = 255u;
    state->match_winner = 255u;
    state->rounds_to_win = 6u;
    state->reward_percent = 100u;
    state->start_money_100 = 35u;
}

bool strike_net_init(strike_net *net)
{
    net_impl *impl;
    if (net == NULL) return false;
    net->implementation = NULL;
    impl = (net_impl *)calloc(1u, sizeof(*impl));
    if (impl == NULL) return false;
    impl->socket_fd = -1;
    strike_net_state_default(&impl->remote);
    net->implementation = impl;
    return true;
}

void strike_net_destroy(strike_net *net)
{
    net_impl *impl;
    if (net == NULL || net->implementation == NULL) return;
    impl = (net_impl *)net->implementation;
    impl_close(impl);
    free(impl);
    net->implementation = NULL;
}

bool strike_net_host(strike_net *net, uint16_t port, char *error, size_t error_capacity)
{
    net_impl *impl;
    struct sockaddr_in address;
    if (net == NULL || net->implementation == NULL) return false;
    impl = (net_impl *)net->implementation;
    impl_close(impl);
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (!open_udp_socket(impl, &address, error, error_capacity)) return false;
    impl->active = true;
    impl->host = true;
    impl->session_id = make_session_id();
    return true;
}

bool strike_net_join(strike_net *net, const char *host_port, char *error, size_t error_capacity)
{
    net_impl *impl;
    char host[256];
    char port[8];
    struct addrinfo hints;
    struct addrinfo *results = NULL;
    struct addrinfo *item;
    bool resolved = false;
    struct sockaddr_in bind_address;
    if (net == NULL || net->implementation == NULL) return false;
    impl = (net_impl *)net->implementation;
    impl_close(impl);
    if (!parse_host_port(host_port, host, sizeof(host), port, sizeof(port))) {
        set_error(error, error_capacity, "Invalid address (expected host:port)");
        return false;
    }
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, port, &hints, &results) != 0 || results == NULL) {
        char message[320];
        (void)snprintf(message, sizeof(message), "Cannot resolve host: %s", host);
        set_error(error, error_capacity, message);
        if (results != NULL) freeaddrinfo(results);
        return false;
    }
    for (item = results; item != NULL; item = item->ai_next) {
        if (item->ai_family == AF_INET && item->ai_addrlen >= (socklen_t)sizeof(impl->peer)) {
            memcpy(&impl->peer, item->ai_addr, sizeof(impl->peer));
            resolved = true;
            break;
        }
    }
    freeaddrinfo(results);
    if (!resolved) {
        set_error(error, error_capacity, "No IPv4 UDP address found for host");
        return false;
    }
    memset(&bind_address, 0, sizeof(bind_address));
    bind_address.sin_family = AF_INET;
    bind_address.sin_addr.s_addr = htonl(INADDR_ANY);
    bind_address.sin_port = htons(0u);
    if (!open_udp_socket(impl, &bind_address, error, error_capacity)) return false;
    impl->active = true;
    impl->host = false;
    impl->has_peer = true;
    impl->session_id = make_session_id() ^ UINT32_C(0x2F71A3D5);
    if (impl->session_id == 0u) impl->session_id = 2u;
    send_hello(impl);
    return true;
}

void strike_net_close(strike_net *net)
{
    if (net == NULL || net->implementation == NULL) return;
    impl_close((net_impl *)net->implementation);
}

void strike_net_send_state_now(strike_net *net, const strike_net_state *local_state)
{
    net_impl *impl;
    if (net == NULL || net->implementation == NULL || local_state == NULL) return;
    impl = (net_impl *)net->implementation;
    if (impl->active && impl->connected) send_state(impl, local_state);
}

void strike_net_send_event(strike_net *net, const strike_net_event *event)
{
    net_impl *impl;
    strike_net_event copy;
    net_writer writer;
    if (net == NULL || net->implementation == NULL || event == NULL) return;
    impl = (net_impl *)net->implementation;
    if (!impl->active || !impl->connected) return;
    copy = *event;
    copy.id = ++impl->next_event_id;
    if (copy.id == 0u) copy.id = ++impl->next_event_id;
    if (impl->pending_count >= NET_PENDING_CAPACITY) {
        memmove(&impl->pending[0], &impl->pending[1],
                (NET_PENDING_CAPACITY - 1u) * sizeof(impl->pending[0]));
        --impl->pending_count;
    }
    impl->pending[impl->pending_count].event = copy;
    impl->pending[impl->pending_count].timer = 0.0f;
    impl->pending[impl->pending_count].retries = 0u;
    ++impl->pending_count;
    write_event(&writer, &copy);
    if (writer.ok) send_raw(impl, writer.data, writer.position, &impl->peer);
}

static void append_output_event(strike_net_event_list *output, const strike_net_event *event)
{
    if (output == NULL || event == NULL || output->count >= STRIKE_NET_MAX_EVENTS_PER_POLL) return;
    output->items[output->count++] = *event;
}

void strike_net_poll(strike_net *net, float dt, const strike_net_state *local_state,
                     strike_net_event_list *out_events)
{
    net_impl *impl;
    uint8_t buffer[256];
    int iteration;
    if (out_events != NULL) out_events->count = 0u;
    if (net == NULL || net->implementation == NULL || local_state == NULL || !isfinite(dt) || dt < 0.0f)
        return;
    impl = (net_impl *)net->implementation;
    if (!impl->active) return;

    for (iteration = 0; iteration < NET_RECEIVE_LIMIT; ++iteration) {
        struct sockaddr_in from;
        socklen_t from_length = (socklen_t)sizeof(from);
        const ssize_t received = recvfrom(impl->socket_fd, buffer, sizeof(buffer), 0,
                                          (struct sockaddr *)&from, &from_length);
        net_reader reader;
        uint8_t packet_type;
        if (received < 0) {
            if (errno == EINTR) { --iteration; continue; }
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ECONNRESET) break;
            break;
        }
        if ((size_t)received < 6u || memcmp(buffer, NET_MAGIC, sizeof(NET_MAGIC)) != 0 ||
            buffer[4] != NET_PROTO_VERSION) continue;
        packet_type = buffer[5];
        reader.data = buffer;
        reader.length = (size_t)received;
        reader.position = 6u;
        reader.ok = true;

        if (packet_type == NET_PACKET_HELLO && impl->host) {
            uint32_t session;
            uint32_t sent_at;
            if (!reader_has(&reader, 8u)) continue;
            session = reader_u32(&reader);
            sent_at = reader_u32(&reader);
            if (!reader.ok) continue;
            {
                const bool fresh = !impl->connected || session != impl->peer_session;
                impl->peer = from;
                impl->has_peer = true;
                impl->connected = true;
                impl->timed_out = false;
                impl->since_receive = 0.0f;
                impl->last_peer_ms = sent_at;
                if (fresh) {
                    impl->peer_session = session;
                    impl->just_connected = true;
                    impl->pending_count = 0u;
                    impl->seen_count = 0u;
                    impl->seen_next = 0u;
                    impl->next_event_id = 0u;
                }
            }
            send_state(impl, local_state);
        } else if (packet_type == NET_PACKET_STATE) {
            strike_net_state state;
            uint32_t sent_at = 0u;
            uint32_t echo_at = 0u;
            bool was_connected;
            memset(&state, 0, sizeof(state));
            if (!read_state(&reader, &state, &sent_at, &echo_at) || !reader.ok) continue;
            was_connected = impl->connected;
            if (impl->host) {
                impl->peer = from;
                impl->has_peer = true;
            }
            impl->connected = true;
            impl->timed_out = false;
            impl->since_receive = 0.0f;
            if (!was_connected) impl->just_connected = true;
            impl->last_peer_ms = sent_at;
            if (echo_at != 0u) {
                const uint32_t rtt = net_now_ms() - echo_at;
                if (rtt < 5000u) {
                    const float sample = (float)rtt;
                    impl->smooth_ping = impl->smooth_ping <= 0.1f ? sample :
                                        (impl->smooth_ping * 0.85f + sample * 0.15f);
                }
            }
            impl->remote = state;
        } else if (packet_type == NET_PACKET_EVENT) {
            strike_net_event event;
            if (!read_event(&reader, &event) || !reader.ok) continue;
            impl->since_receive = 0.0f;
            send_ack(impl, event.id, &from);
            if (!has_seen_event(impl, event.id)) {
                remember_event_id(impl, event.id);
                append_output_event(out_events, &event);
            }
        } else if (packet_type == NET_PACKET_ACK) {
            uint32_t id;
            size_t i;
            if (!reader_has(&reader, 4u)) continue;
            id = reader_u32(&reader);
            impl->since_receive = 0.0f;
            for (i = 0u; i < impl->pending_count; ++i) {
                if (impl->pending[i].event.id == id) {
                    memmove(&impl->pending[i], &impl->pending[i + 1u],
                            (impl->pending_count - i - 1u) * sizeof(impl->pending[0]));
                    --impl->pending_count;
                    break;
                }
            }
        } else if (packet_type == NET_PACKET_BYE) {
            if (impl->connected) {
                impl->connected = false;
                impl->timed_out = true;
            }
        }
    }

    if (impl->connected) {
        size_t i = 0u;
        impl->since_receive += dt;
        if (impl->since_receive > NET_TIMEOUT_SECONDS) {
            impl->connected = false;
            impl->timed_out = true;
            impl->pending_count = 0u;
            return;
        }
        impl->send_timer += dt;
        if (impl->send_timer >= NET_STATE_INTERVAL) {
            impl->send_timer = 0.0f;
            send_state(impl, local_state);
        }
        while (i < impl->pending_count) {
            net_pending_event *pending = &impl->pending[i];
            pending->timer += dt;
            if (pending->timer >= NET_EVENT_RETRY_INTERVAL) {
                net_writer writer;
                pending->timer = 0.0f;
                ++pending->retries;
                if (pending->retries > NET_EVENT_MAX_RETRIES) {
                    memmove(pending, pending + 1u,
                            (impl->pending_count - i - 1u) * sizeof(impl->pending[0]));
                    --impl->pending_count;
                    continue;
                }
                write_event(&writer, &pending->event);
                if (writer.ok) send_raw(impl, writer.data, writer.position, &impl->peer);
            }
            ++i;
        }
    } else if (!impl->host && !impl->timed_out) {
        impl->hello_timer += dt;
        if (impl->hello_timer >= NET_HELLO_INTERVAL) {
            impl->hello_timer = 0.0f;
            send_hello(impl);
        }
    }
}

bool strike_net_active(const strike_net *net)
{
    const net_impl *impl = net != NULL ? (const net_impl *)net->implementation : NULL;
    return impl != NULL && impl->active;
}

bool strike_net_is_host(const strike_net *net)
{
    const net_impl *impl = net != NULL ? (const net_impl *)net->implementation : NULL;
    return impl != NULL && impl->active && impl->host;
}

bool strike_net_connected(const strike_net *net)
{
    const net_impl *impl = net != NULL ? (const net_impl *)net->implementation : NULL;
    return impl != NULL && impl->connected;
}

bool strike_net_timed_out(const strike_net *net)
{
    const net_impl *impl = net != NULL ? (const net_impl *)net->implementation : NULL;
    return impl != NULL && impl->timed_out;
}

bool strike_net_consume_just_connected(strike_net *net)
{
    net_impl *impl = net != NULL ? (net_impl *)net->implementation : NULL;
    bool result;
    if (impl == NULL) return false;
    result = impl->just_connected;
    impl->just_connected = false;
    return result;
}

int strike_net_ping_ms(const strike_net *net)
{
    const net_impl *impl = net != NULL ? (const net_impl *)net->implementation : NULL;
    return impl != NULL ? (int)(impl->smooth_ping + 0.5f) : 0;
}

uint16_t strike_net_local_port(const strike_net *net)
{
    const net_impl *impl = net != NULL ? (const net_impl *)net->implementation : NULL;
    return impl != NULL ? ntohs(impl->local.sin_port) : 0u;
}

const strike_net_state *strike_net_remote_state(const strike_net *net)
{
    const net_impl *impl = net != NULL ? (const net_impl *)net->implementation : NULL;
    return impl != NULL ? &impl->remote : NULL;
}
