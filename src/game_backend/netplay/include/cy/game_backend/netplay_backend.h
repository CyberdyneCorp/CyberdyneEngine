// SPDX-License-Identifier: MIT
#pragma once
// cy/game_backend/netplay_backend.h — the adapter behind ABI 1.19's `net_*` entries. Issue #82.
//
// `NetplayAdapter` is a `cy::abi::game::NetworkBackend` over a `cy::netplay::NetplaySession` it
// makes when the game hosts or joins: the socket (a UDP socket, or one a test supplies), the keys
// (the operating system's generator, or one a test supplies), the components the game declared
// replicated, translated from the ABI's records into `net::DynamicComponent`s.
//
// THE EMBEDDER drives it: `tick()` once a fixed tick, after the game's own step, and `frame()`
// once a presented frame, before the game's frame update — so what the game reads in `onUpdate`
// (where everyone else is drawn) is this frame's. It tells the game what it was started to do with
// `set_launch()`, which `net_launch` hands back.

#include <cy/abi/game/network.h>
#include <cy/abi/host.h>
#include <cy/core/memory/array.h>
#include <cy/game_backend/netplay.h>
#include <cy/networking/datagram_socket.h>

#include <memory>

namespace cy::game_backend {

/// Microseconds on the embedder's clock: steady, and the same clock `tick` and `frame` are given.
using NetClockFn = u64 (*)(void* user) noexcept;

class NetplayAdapter final : public abi::game::NetworkBackend {
public:
    NetplayAdapter(Allocator& allocator, const netplay::NetplayWorld& world, NetClockFn clock,
                   void* clock_user) noexcept;
    ~NetplayAdapter() override;

    NetplayAdapter(const NetplayAdapter&) = delete;
    NetplayAdapter& operator=(const NetplayAdapter&) = delete;
    NetplayAdapter(NetplayAdapter&&) = delete;
    NetplayAdapter& operator=(NetplayAdapter&&) = delete;

    // --- The embedder's ------------------------------------------------------------------------

    /// What `net_launch` answers: the embedder's command line.
    void set_launch(const CyNetLaunch& launch) noexcept { launch_ = launch; }
    /// The port hosting listens on when neither the game nor the launch names one.
    void set_default_port(u16 port) noexcept { default_port_ = port; }
    /// A test's socket in place of a UDP one, its entropy in place of the operating system's, and
    /// the server's static secret in place of a fresh one. Borrowed.
    void use_socket(net::DatagramSocket* socket) noexcept { injected_socket_ = socket; }
    void use_entropy(net::crypto::EntropySource entropy) noexcept { entropy_ = entropy; }
    void use_secret(const net::crypto::Key& secret) noexcept;
    /// Platform and build in the compatibility scope.
    void set_scope(const char* platform, const char* architecture, u64 build_id) noexcept;

    /// One fixed tick, after the game's step.
    [[nodiscard]] Status tick() noexcept;
    /// One presented frame, before the game's frame update.
    void frame() noexcept;

    /// The session, while there is one. What a renderer reads remote players from.
    [[nodiscard]] netplay::NetplaySession* session() noexcept { return session_.get(); }
    [[nodiscard]] const netplay::NetplaySession* session() const noexcept {
        return session_.get();
    }
    /// The public key a joining player needs to join this end when it hosts. Made with the adapter.
    [[nodiscard]] const net::crypto::Key& public_key() const noexcept { return keys_.public_key; }

    // --- abi::game::NetworkBackend -------------------------------------------------------------

    CyResult launch(CyNetLaunch& out) const noexcept override;
    CyResult replicate(::CyWorld_T& world, CyComponentTypeId component,
                       Span<const CyNetField> fields) noexcept override;
    CyResult host(const CyNetSessionDesc& desc) noexcept override;
    CyResult join(const CyNetSessionDesc& desc) noexcept override;
    CyResult leave() noexcept override;
    CyResult status(CyNetStatus& out) const noexcept override;
    CyResult players(Span<CyNetPlayerInfo> out, u32& out_count) const noexcept override;
    CyResult submit(const CyNetInput& input) noexcept override;
    CyResult input(CyNetPlayer player, CyNetInput& out) const noexcept override;
    CyResult hitscan(const CyNetShot& shot, CyNetHit& out) noexcept override;
    CyResult send(const CyNetEvent& event) noexcept override;
    CyResult events(u64 first, Span<CyNetEvent> out, u32& out_count) const noexcept override;
    CyResult control(CyNetPlayer player, const CyNetControl& control) noexcept override;

private:
    [[nodiscard]] netplay::NetplayConfig config_of(const CyNetSessionDesc& desc) const noexcept;
    [[nodiscard]] CyResult open(const CyNetSessionDesc& desc, u16 port) noexcept;
    [[nodiscard]] u64 now() const noexcept { return clock_(clock_user_); }

    Allocator* allocator_;
    netplay::NetplayWorld world_;
    NetClockFn clock_;
    void* clock_user_;
    CyNetLaunch launch_{};
    u16 default_port_ = 27016;
    net::DatagramSocket* injected_socket_ = nullptr;
    std::unique_ptr<net::UdpSocket> socket_;
    net::crypto::EntropySource entropy_;
    net::crypto::KeyPair keys_{};
    const char* platform_ = "host";
    const char* architecture_ = "host";
    u64 build_id_ = 1;
    /// What the game declared replicated, by the ABI's component id.
    struct Declared {
        CyComponentTypeId component = 0;
        std::unique_ptr<net::DynamicComponent> type;
    };
    Array<Declared*> declared_;
    std::unique_ptr<netplay::NetplaySession> session_;
};

/// Bind `adapter` as `host.game.network`, or unbind with null.
void bind_network(cy::abi::Host& host, NetplayAdapter* adapter) noexcept;

}  // namespace cy::game_backend
