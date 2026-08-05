# NAT Traversal (ICE / STUN / UDP Hole Punching) Specification

## 1. Overview & Architecture

Peer-to-peer applications operating on residential networks face NAT (Network Address Translation) gateways and stateful firewalls that block unsolicited incoming packets.

The project implements an **Interactive Connectivity Establishment (ICE)** framework (RFC 5245) combined with **Session Traversal Utilities for NAT (STUN)** (RFC 5389) and simultaneous **UDP Hole Punching**.

```
                       ┌──────────────────┐
                       │   STUN Server    │
                       │ (stun.l.google)  │
                       └────────┬─────────┘
                                │
               STUN Binding Req │ Resp (srflx: 203.0.113.5:19302)
                                │
          ┌─────────────────────┴─────────────────────┐
          │                                           │
   ┌──────┴──────┐                             ┌──────┴──────┐
   │ NAT Gateway │                             │ NAT Gateway │
   │   (Peer A)  │                             │   (Peer B)  │
   └──────┬──────┘                             └──────┬──────┘
          │                                           │
          │ ◄═════════ Direct UDP Hole Punch ═══════► │
          │                                           │
   ┌──────┴──────┐                             ┌──────┴──────┐
   │   Peer A    │                             │   Peer B    │
   └─────────────┘                             └─────────────┘
```

---

## 2. Candidate Gathering & Priority Calculation

`NatTraversal` gathers local candidates for peer connectivity:

1. **Host Candidates**: Directly bound IP addresses on physical/virtual network interfaces (e.g. `192.168.1.50:9001`).
2. **Server-Reflexive Candidates (`srflx`)**: External public IP and port discovered by querying a STUN server via a Binding Request (e.g. `203.0.113.5:45120`).
3. **Relay Candidates (`relay`)**: External TURN relay endpoints (if configured).

### Priority Formula (RFC 5245 §4.1.2.1)
Each candidate is assigned a 32-bit unsigned priority integer:

$$\text{Priority} = (2^{24} \times \text{TypePreference}) + (2^8 \times \text{LocalPreference}) + (256 - \text{ComponentID})$$

| Candidate Type | TypePreference Value |
|---|---|
| Host Candidate | `126` |
| Peer-Reflexive Candidate (`prflx`) | `110` |
| Server-Reflexive Candidate (`srflx`) | `100` |
| Relay Candidate (`relay`) | `0` |

---

## 3. Candidate Pairing & Hole Punching Algorithm

### 3.1 Candidate Pair List Formation
1. Local and remote candidates are cross-product paired.
2. Candidate pairs are ordered by **Pair Priority**:

$$\text{PairPriority} = 2^{32} \times \min(G, D) + 2 \times \max(G, D) + (G > D ? 1 : 0)$$

where $G$ is the priority of the controlling agent's candidate, and $D$ is the controlled agent's candidate priority.

### 3.2 Simultaneous UDP Hole Punching Protocol
```
Peer A                                                     Peer B
  │                                                          │
  ├─────── Send 5 UDP "HOLE" Packets to Peer B Port ────────►│ (Blocked initially)
  │                                                          │
  │◄────── Send 5 UDP "HOLE" Packets to Peer A Port ─────────┤ (Opens Peer B NAT mapping)
  │                                                          │
  ├─────── UDP Packet Arrives at Peer B (NAT Filter Open)───►│
  │                                                          │
  │◄────── UDP Packet Arrives at Peer A (NAT Filter Open)────┤
  │                                                          │
  Note over Peer A,Peer B: Bi-directional Hole Punch Established!
```

---

## 4. NAT Type Support & Limitations Matrix

| NAT Type | Behavior Description | Direct P2P Direct Support? | Mechanism Used |
|---|---|---|---|
| **Full Cone NAT** | Translates internal IP:Port to external IP:Port. Accepts inbound from ANY external host. | **YES** | STUN Server-Reflexive discovery. |
| **Restricted Cone NAT** | Accept inbound packets only from external IPs that internal node has previously sent packets to. | **YES** | UDP Hole Punching (outbound packet opens IP filter). |
| **Port-Restricted Cone NAT** | Accepts inbound only from external IP AND Port that internal node sent packets to. | **YES** | Simultaneous UDP Hole Punching to target port. |
| **Symmetric NAT** | Assigns a NEW random external port for EVERY distinct destination IP:Port. | **NO (Direct Hole Punch Fails)** | Requires TURN Relay fallback or bootstrap proxy node relay. |

### Technical Explanation of Symmetric NAT Limitations
When a node behind Symmetric NAT sends a STUN request to `stun.l.google.com:19302`, the NAT assigns public port `P1`. When that same node attempts a hole punch to Peer B (`198.51.100.10:9001`), the Symmetric NAT assigns a **different, random public port `P2`**. Because Peer B sends hole-punch packets targeting `P1`, the packets are dropped by the NAT firewall.
