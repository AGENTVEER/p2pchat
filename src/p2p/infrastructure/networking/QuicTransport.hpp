#pragma once

// src/p2p/infrastructure/networking/QuicTransport.hpp
// ADR-011: QUIC transport adapter backed by TCP socket until msquic C++ binding is integrated.

#include "p2p/infrastructure/networking/TcpTransport.hpp"

namespace p2p {

class QuicTransport : public TcpTransport {
public:
    using TcpTransport::TcpTransport;
};

class QuicServerTransport : public TcpServerTransport {
public:
    using TcpServerTransport::TcpServerTransport;
};

}  // namespace p2p
