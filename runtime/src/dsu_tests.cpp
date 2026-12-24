// SPDX-License-Identifier: GPL-3.0-only
// Cemuhook DSU client (dsu_protocol.h): the CRC, the client's requests, pad data as SC2DSU writes it, the motion
// conversion (checked against the 2026 Steam Controller's own HID decoder), the motion clock, dsu.ini parsing, and
// sensorless-pad-only attachment selection.

#include "galaxy/dsu_client.h"
#include "galaxy/dsu_protocol.h"
#include "galaxy/steam_controller.h"
#include "galaxy/switch_controller.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {

namespace dsu = galaxy::input::dsu;
namespace sv = galaxy::input::steam;
namespace sw = galaxy::input::switch_hid;
namespace host = galaxy::host;
using Bytes = std::vector<std::uint8_t>;

int g_failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        ++g_failures;
    }
}

bool close_to(float a, float b, float tolerance = 1e-4f) {
    return std::fabs(a - b) <= tolerance;
}

void put16(Bytes& b, std::size_t at, std::int32_t v) {
    b[at] = static_cast<std::uint8_t>(v);
    b[at + 1] = static_cast<std::uint8_t>(v >> 8);
}
void put32(Bytes& b, std::size_t at, std::uint32_t v) {
    for (std::size_t i = 0; i < 4; ++i) b[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
}
void put64(Bytes& b, std::size_t at, std::uint64_t v) {
    for (std::size_t i = 0; i < 8; ++i) b[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
}
void putf(Bytes& b, std::size_t at, float v) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    put32(b, at, bits);
}
std::uint32_t get32(const Bytes& b, std::size_t at) {
    return static_cast<std::uint32_t>(b[at]) | (static_cast<std::uint32_t>(b[at + 1]) << 8) |
           (static_cast<std::uint32_t>(b[at + 2]) << 16) | (static_cast<std::uint32_t>(b[at + 3]) << 24);
}
std::uint32_t crc_with_field_zeroed(Bytes b) {
    put32(b, 8, 0);
    return dsu::crc32(b);
}

struct Motion {
    std::array<float, 3> accel_g{};
    std::array<float, 3> gyro_dps{};
};

Bytes server_pad_data(std::uint8_t slot, std::uint32_t packet, std::uint64_t timestamp_us, const Motion& m) {
    Bytes b(100, 0);
    std::memcpy(b.data(), "DSUS", 4);
    put16(b, 4, 1001);
    put16(b, 6, static_cast<std::int32_t>(b.size() - 16));
    put32(b, 12, 0x12345678u);
    put32(b, 16, dsu::kMessagePadData);
    b[20] = slot;
    b[21] = 2;
    b[22] = 2;
    b[23] = 1;
    for (std::size_t i = 0; i < 6; ++i) b[24 + i] = static_cast<std::uint8_t>(0xA0 + i);
    b[30] = 0;
    b[31] = 1;
    put32(b, 32, packet);
    b[40] = b[41] = b[42] = b[43] = 128;
    put64(b, 68, timestamp_us);
    for (std::size_t i = 0; i < 3; ++i) {
        putf(b, 76 + 4 * i, m.accel_g[i]);
        putf(b, 88 + 4 * i, m.gyro_dps[i]);
    }
    put32(b, 8, crc_with_field_zeroed(b));
    return b;
}

void test_crc() {
    const char* check = "123456789";
    const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(check), 9);
    expect(dsu::crc32(bytes) == 0xCBF43926u, "CRC-32 check value");
    expect(dsu::crc32({}) == 0u, "CRC-32 of nothing");
}

void test_requests() {
    std::array<std::uint8_t, 64> out{};
    const std::size_t version = dsu::build_version_request(0xCAFEu, out);
    Bytes v(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(version));
    expect(version == 20u && std::memcmp(v.data(), "DSUC", 4) == 0, "version request: size and magic");
    expect(v[4] == 0xE9 && v[5] == 0x03 && v[6] == 4 && v[7] == 0, "version request: protocol 1001, length 4");
    expect(get32(v, 12) == 0xCAFEu && get32(v, 16) == dsu::kMessageVersion, "version request: id and type");
    expect(get32(v, 8) == crc_with_field_zeroed(v), "version request: CRC");

    constexpr std::uint8_t kSlots[] = {0, 1, 2, 3, 4};
    const std::size_t ports = dsu::build_ports_request(7u, kSlots, out);
    Bytes p(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(ports));
    expect(ports == 28u && get32(p, 20) == 4u && p[24] == 0 && p[27] == 3, "ports request: at most four slots");
    expect(get32(p, 8) == crc_with_field_zeroed(p), "ports request: CRC");

    const std::size_t by_slot = dsu::build_pad_data_request(7u, 2, false, out);
    Bytes s(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(by_slot));
    expect(by_slot == 28u && get32(s, 16) == dsu::kMessagePadData && s[20] == 1 && s[21] == 2,
           "pad data request by slot");
    expect(s[6] == 12 && get32(s, 8) == crc_with_field_zeroed(s), "pad data request: length and CRC");
    const std::size_t all = dsu::build_pad_data_request(7u, 3, true, out);
    expect(all == 28u && out[20] == 0 && out[21] == 0, "pad data request for every slot");

    std::array<std::uint8_t, 8> small{};
    expect(dsu::build_version_request(1u, small) == 0u && dsu::build_pad_data_request(1u, 0, true, small) == 0u,
           "a buffer too small writes nothing");
}

void test_pad_data() {
    const Motion m{{0.25f, -1.0f, 0.5f}, {10.0f, -20.0f, 30.0f}};
    const Bytes packet = server_pad_data(1, 42, 123'456'789ull, m);
    expect(dsu::validate_server_packet(packet) == dsu::kMessagePadData, "a server packet validates");
    const auto pad = dsu::parse_pad_data(packet);
    expect(pad.has_value(), "pad data parses");
    if (pad) {
        expect(pad->slot == 1 && pad->slot_state == 2 && pad->model == 2 && pad->active, "slot header");
        expect(pad->packet_number == 42 && pad->motion_timestamp_us == 123'456'789ull, "packet number and clock");
        expect(close_to(pad->accel_g[0], 0.25f) && close_to(pad->accel_g[1], -1.0f) &&
                   close_to(pad->accel_g[2], 0.5f),
               "accelerometer as sent");
        expect(close_to(pad->gyro_dps[0], 10.0f) && close_to(pad->gyro_dps[1], -20.0f) &&
                   close_to(pad->gyro_dps[2], 30.0f),
               "gyroscope as sent");
    }

    Bytes bad_crc = packet;
    bad_crc[80] ^= 0x01u;
    expect(!dsu::parse_pad_data(bad_crc), "a changed byte fails the CRC");
}

Motion sc2dsu_motion(const std::array<int, 6>& raw) {
    const auto g = [](int v) { return static_cast<float>(v) / 32768.0f * 2.0f; };
    const auto dps = [](int v) { return static_cast<float>(v) / 32768.0f * 2000.0f; };
    return Motion{{-g(raw[0]), -g(raw[2]), g(raw[1])}, {dps(raw[3]), -dps(raw[5]), dps(raw[4])}};
}

sw::ImuSample native_sample(const std::array<int, 6>& raw) {
    Bytes r(46, 0);
    r[0] = sv::kReportStateBle;
    put32(r, 30, 1000);
    for (std::size_t i = 0; i < 6; ++i) put16(r, 34 + 2 * i, raw[i]);
    sv::SensorClock clock;
    sw::DecodedState state;
    if (!sv::decode_report(r, clock, state) || state.imu_count != 1) return {};
    return state.imu[0];
}

bool same_sample(const sw::ImuSample& a, const sw::ImuSample& b) {
    for (std::size_t i = 0; i < 3; ++i) {
        if (!close_to(a.accel[i], b.accel[i], 1e-3f) || !close_to(a.gyro[i], b.gyro[i], 1e-3f)) return false;
    }
    return true;
}

void test_steam_controller_through_sc2dsu() {
    const std::array<std::array<int, 6>, 3> samples{{
        {0, 0, 16384, 0, 0, 0},
        {0, 0, 16384, 0, 0, -2048},
        {1200, -3400, 15800, -900, 2400, 3100},
    }};
    for (const auto& raw : samples) {
        const sw::ImuSample native = native_sample(raw);
        const Bytes packet = server_pad_data(0, 1, 1000, sc2dsu_motion(raw));
        const auto pad = dsu::parse_pad_data(packet);
        expect(pad.has_value() && same_sample(dsu::to_imu_sample(*pad), native),
               "SC2DSU's Steam Controller motion matches Nebula's native reading");
    }
}

void test_pointer_direction() {
    sw::SwitchMotion motion;
    sw::MotionSettings settings{};
    settings.shake = false;
    const float dt = 0.004f;
    std::uint64_t t = 1'000'000;
    const auto feed = [&](const Motion& m, float seconds, float& x, float& y) {
        for (int i = 0; i < static_cast<int>(seconds / dt); ++i) {
            const auto pad = dsu::parse_pad_data(server_pad_data(0, static_cast<std::uint32_t>(i + 1), t, m));
            t += 4000;
            if (!pad) continue;
            const sw::SwitchMotion::Output out = motion.feed(dsu::to_imu_sample(*pad), dt, t, settings);
            x += out.pointer_x;
            y += out.pointer_y;
        }
    };
    float x = 0.0f;
    float y = 0.0f;
    const Motion rest{{0.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    feed(rest, 1.5f, x, y);
    expect(motion.gravity_ready() && close_to(motion.gravity()[1], 1.0f, 0.05f), "gravity settles up at rest");
    x = y = 0.0f;
    feed(Motion{{0.0f, -1.0f, 0.0f}, {0.0f, 40.0f, 0.0f}}, 1.0f, x, y);
    expect(x > 1.6f && x < 2.4f && std::fabs(y) < 0.1f, "turning right 40 degrees moves a picture width right");
}

void test_sample_dt() {
    expect(close_to(dsu::sample_dt(1000, 5000, 0.02f), 0.004f, 1e-7f), "dt from the server's clock");
    expect(close_to(dsu::sample_dt(0xFFFFF000ull, 0x00000F90ull, 0.02f), 0.00808f, 1e-7f),
           "the 32-bit clock wraps");
    expect(close_to(dsu::sample_dt(0, 5000, 0.02f), 0.02f), "no previous sample: the host's dt");
}

void test_config() {
    const dsu::DsuConfig defaults{};
    expect(dsu::parse_config("") == defaults, "empty file: the defaults");
    expect(dsu::parse_config(dsu::default_config_text()) == defaults, "the written file reads as the defaults");

    const dsu::DsuConfig c = dsu::parse_config(
        "enabled = off\r\n"
        "server=192.168.1.20\n"
        "slot=2\n"
        "shake=nunchuk\n");
    expect(!c.enabled && c.server == "192.168.1.20" && c.slot == 2 && c.shake == dsu::ShakeTarget::Nunchuk,
           "server settings");

    dsu::DsuConfig o{};
    dsu::apply_server_override("10.0.0.5:26800", o);
    expect(o.server == "10.0.0.5" && o.port == 26800, "override host and port");
}

void test_attach_picker() {
    std::uint64_t sticky = ~std::uint64_t{0};
    const std::array<host::DsuMotionAttachCandidate, 1> only_native{{
        {.connected = true, .has_native_imu = true, .has_input = true, .is_xbox = false, .pad_key = 1},
    }};
    expect(!host::pick_dsu_motion_pad(only_native, sticky), "native IMU pad alone does not take DSU");

    const std::array<host::DsuMotionAttachCandidate, 2> steam_layout{{
        {.connected = true, .has_native_imu = false, .has_input = true, .is_xbox = true, .pad_key = 10},
        {.connected = true, .has_native_imu = false, .has_input = false, .is_xbox = false, .pad_key = 20},
    }};
    const auto xbox = host::pick_dsu_motion_pad(steam_layout, sticky);
    expect(xbox && *xbox == 0u, "Steam Input's Xbox pad gets DSU motion");

    sticky = ~std::uint64_t{0};
    const std::array<host::DsuMotionAttachCandidate, 2> dual_sensorless{{
        {.connected = true, .has_native_imu = false, .has_input = false, .is_xbox = false, .pad_key = 1},
        {.connected = true, .has_native_imu = false, .has_input = false, .is_xbox = true, .pad_key = 2},
    }};
    expect(host::pick_dsu_motion_pad(dual_sensorless, sticky) == 1u, "XInput pad preferred as fallback");

    sticky = ~std::uint64_t{0};
    const std::array<host::DsuMotionAttachCandidate, 2> sticky_test{{
        {.connected = true, .has_native_imu = false, .has_input = true, .is_xbox = false, .pad_key = 100},
        {.connected = true, .has_native_imu = false, .has_input = false, .is_xbox = true, .pad_key = 200},
    }};
    const auto picked = host::pick_dsu_motion_pad(sticky_test, sticky);
    expect(picked && *picked == 0u && sticky == 100u, "sticky target follows the pad that had input");
}

}  // namespace

int main() {
    test_crc();
    test_requests();
    test_pad_data();
    test_steam_controller_through_sc2dsu();
    test_pointer_direction();
    test_sample_dt();
    test_config();
    test_attach_picker();
    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "dsu tests passed\n";
    return 0;
}