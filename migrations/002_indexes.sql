-- 002_indexes.sql
-- Indexes for performant lookups and sweeps

CREATE INDEX IF NOT EXISTS idx_peers_last_seen ON peers(last_seen);
CREATE INDEX IF NOT EXISTS idx_peers_fail_count ON peers(fail_count);
CREATE INDEX IF NOT EXISTS idx_messages_conversation ON messages(conversation_id, timestamp DESC);
CREATE INDEX IF NOT EXISTS idx_delivery_state ON message_delivery_states(delivery_state);
CREATE INDEX IF NOT EXISTS idx_transfers_status ON file_transfers(status);
CREATE INDEX IF NOT EXISTS idx_transfers_peer ON file_transfers(peer_id);
CREATE INDEX IF NOT EXISTS idx_offline_peer ON offline_messages(peer_id);
CREATE INDEX IF NOT EXISTS idx_offline_expiry ON offline_messages(expires_at);
CREATE INDEX IF NOT EXISTS idx_dht_expiry ON dht_records(expires_at);
