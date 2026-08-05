# Kademlia Distributed Hash Table (DHT) Specification

## 1. Node Identifier & XOR Distance Metric

The network uses a 160-bit identification space based on the Kademlia DHT routing algorithm.

### 1.1 NodeID Representation
Each node in the network is identified by a 160-bit integer ($20$ bytes) generated deterministically from the BLAKE2b hash of the node's Ed25519 identity public key:

$$\text{NodeID} = \text{BLAKE2b-160}(\text{Ed25519\_PubKey})$$

### 1.2 XOR Metric Definition
Distance between two keys or node IDs $A$ and $B$ is defined as the bitwise XOR operation interpreted as an unsigned integer:

$$d(A, B) = A \oplus B$$

#### Mathematical Properties of XOR Distance
1. **Identity**: $d(A, B) = 0 \iff A = B$
2. **Symmetry**: $d(A, B) = d(B, A)$
3. **Triangle Inequality**: $d(A, C) \le d(A, B) \oplus d(B, C)$

---

## 2. K-Bucket Data Structure & Routing Table

The `RoutingTable` manages 160 `KBucket` instances indexed by the logarithmic distance from self:

$$\text{bucket\_index}(N) = 159 - \text{leading\_zeros}(\text{SelfID} \oplus N)$$

```
Routing Table (SelfID: 0x4F2A...)
├── KBucket 0   [Bit 0 differs: Distance 2^159..2^160-1]  -> Max 20 Nodes
├── KBucket 1   [Bit 1 differs: Distance 2^158..2^159-1]  -> Max 20 Nodes
│   ...
└── KBucket 159 [Bit 159 differs: Distance 1..1]          -> Max 20 Nodes
```

### 2.1 Bucket Rules & Eviction Policy
- **Bucket Size ($K$)**: $K = 20$.
- **Parallelism ($\alpha$)**: $\alpha = 3$ concurrent queries during iterative lookup.
- **Eviction Protocol (Least-Recently Seen First)**:
  1. When a new contact $N$ is received for a full bucket, $N$ is placed in the `replacement_cache`.
  2. The application pings the least-recently seen node $LRS$ at the back of the bucket.
  3. If $LRS$ responds within 5 seconds, $LRS$ moves to the front of the bucket and $N$ is discarded.
  4. If $LRS$ fails to respond, $LRS$ is evicted and $N$ is promoted from `replacement_cache` into the bucket.

---

## 3. Core Kademlia RPC Specification

### 3.1 PING / PONG
Validates peer responsiveness.
- **Request**: `Ping { bytes nonce }`
- **Response**: `Pong { bytes nonce }`

### 3.2 FIND_NODE
Locates the $K$ closest known nodes to a given 160-bit target ID.
- **Request**: `FindNodeRequest { NodeId target }`
- **Response**: `FindNodeResponse { repeated NodeInfo nodes }` (up to 20 nodes, sorted by XOR distance).

### 3.3 FIND_VALUE
Retrieves stored arbitrary byte values associated with a 20-byte key.
- **Request**: `FindValueRequest { bytes key }`
- **Response**: `FindValueResponse { bool found, bytes value, repeated NodeInfo nodes }`
  - If `found == true`: returns the stored `value`.
  - If `found == false`: returns the $K$ closest nodes to the target key.

### 3.4 STORE
Stores a key-value pair across nearest DHT storage nodes with a TTL.
- **Request**: `StoreRequest { bytes key, bytes value, int64 ttl_seconds }`
- **Response**: `StoreResponse { bool success }`

---

## 4. Iterative Lookup Algorithm

```
Algorithm: IterativeLookup(target_id, find_value_mode)
Input: 160-bit Target ID, Boolean Flag
Output: Array of K closest NodeInfo objects or Stored Value

1. Shortlist <- Select alpha (3) closest nodes from local RoutingTable to target_id.
2. Mark all nodes in Shortlist as un-queried.
3. While not converged:
    a. Select up to alpha un-queried nodes from Shortlist.
    b. If no un-queried nodes remain, BREAK.
    c. Concurrently issue FIND_NODE (or FIND_VALUE) to selected nodes.
    d. For each response:
        i.   If find_value_mode AND value returned: RETURN Value.
        ii.  Add returned nodes to Shortlist.
        iii. Mark queried node as queried.
    e. Sort Shortlist by XOR distance to target_id.
    f. Trim Shortlist to K (20) items.
    g. If closest node in Shortlist has not changed for 2 consecutive rounds:
        CONVERGED -> BREAK.
4. RETURN K closest nodes in Shortlist.
```

---

## 5. Bucket Refresh, Value Expiration & Replication

- **Bucket Refresh**: Any bucket that has not seen an update or query for 3600 seconds (1 hour) is refreshed by generating a random target ID within its range and running an `IterativeLookup`.
- **Value TTL**: Stored values expire after 24 hours (`86400` seconds).
- **Republishing**: The original publisher of a key-value pair periodically re-stores the value every 1 hour to maintain availability.
