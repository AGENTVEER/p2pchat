#pragma once

// include/p2p/common/Types.hpp
// Convenience aggregation header for all common types.
// Domain headers should include specific value object headers directly,
// but this header is useful for composition root and test code.

#include "p2p/common/Error.hpp"
#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/common/valueobjects/ConversationId.hpp"
#include "p2p/common/valueobjects/TransferId.hpp"
#include "p2p/common/valueobjects/SessionId.hpp"
#include "p2p/common/valueobjects/PublicKey.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
