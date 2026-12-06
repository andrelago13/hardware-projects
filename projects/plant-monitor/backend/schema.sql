CREATE TABLE IF NOT EXISTS readings (
  id BIGSERIAL PRIMARY KEY,
  ts TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  device_id TEXT NOT NULL,
  temperature_c DOUBLE PRECISION,
  humidity_pct DOUBLE PRECISION,
  soil_moisture_pct INTEGER,
  uptime_seconds BIGINT NOT NULL DEFAULT 0,
  boot_count INTEGER NOT NULL DEFAULT 0
);

-- Migration if table already exists with NOT NULL sensor columns:
ALTER TABLE readings
  ALTER COLUMN temperature_c DROP NOT NULL,
  ALTER COLUMN humidity_pct DROP NOT NULL,
  ALTER COLUMN soil_moisture_pct DROP NOT NULL;

CREATE INDEX IF NOT EXISTS idx_readings_device_ts
  ON readings (device_id, ts DESC);
