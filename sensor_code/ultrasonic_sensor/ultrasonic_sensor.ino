// ── Pin config ────────────────────────────────────────────────────────────────
const int TRIG_PIN = 9;
const int ECHO_PIN = 10;

// ── Tuning constants ──────────────────────────────────────────────────────────
const float MAX_DISTANCE_CM   = 400.0;  // HC-SR04 max reliable range
const float MIN_DISTANCE_CM   =   2.0;  // HC-SR04 min reliable range
const float ALPHA             =   0.2;  // EMA smoothing (0=frozen, 1=raw)
const unsigned long LOOP_MS   =   100;  // Target loop period (10 Hz)
const unsigned int  MEDIAN_N  =     5;  // Samples per median filter pass
const float MIN_DT            =  0.001; // 1 ms guard against dt == 0

// ── State ─────────────────────────────────────────────────────────────────────
float smoothed_distance = -1.0;   // -1 = not yet initialised
float smoothed_speed    =  0.0;
unsigned long prev_time =  0;

// ── Helpers ───────────────────────────────────────────────────────────────────

/** Single raw reading from HC-SR04. Returns -1 on timeout or out-of-range. */
float rawDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // Timeout = 2 * MAX_DISTANCE_CM / 0.034 µs
  unsigned long timeout_us = (unsigned long)(2.0 * MAX_DISTANCE_CM / 0.034 + 500);
  long duration = pulseIn(ECHO_PIN, HIGH, timeout_us);

  if (duration == 0) return -1.0;  // Timeout → no echo

  float d = duration * 0.034 / 2.0;
  if (d < MIN_DISTANCE_CM || d > MAX_DISTANCE_CM) return -1.0;
  return d;
}

/** Median of MEDIAN_N raw samples — removes spike noise. */
float medianDistance() {
  float samples[MEDIAN_N];
  int   valid = 0;

  for (int i = 0; i < MEDIAN_N; i++) {
    float d = rawDistance();
    if (d > 0) samples[valid++] = d;
    delayMicroseconds(500);  // Short gap between pulses
  }

  if (valid == 0) return -1.0;

  // Insertion sort (tiny N, fine here)
  for (int i = 1; i < valid; i++) {
    float key = samples[i];
    int j = i - 1;
    while (j >= 0 && samples[j] > key) { samples[j + 1] = samples[j]; j--; }
    samples[j + 1] = key;
  }
  return samples[valid / 2];
}

/** Exponential moving average. */
float ema(float new_val, float prev_val, float alpha) {
  return alpha * new_val + (1.0 - alpha) * prev_val;
}

// ── Arduino entry points ───────────────────────────────────────────────────────

void setup() {
  Serial.begin(9600);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  prev_time = millis();
}

void loop() {
  unsigned long current_time = millis();
  float dt = (current_time - prev_time) / 1000.0;

  // Guard: skip if dt is too small (shouldn't happen, but be safe)
  if (dt < MIN_DT) return;

  // 1. Get filtered distance
  float raw_dist = medianDistance();
  if (raw_dist < 0) {
    // Bad read — hold last good values, don't corrupt speed/accel
    prev_time = current_time;
    return;
  }

  // 2. Initialise smoothed distance on first valid read
  if (smoothed_distance < 0) {
    smoothed_distance = raw_dist;
    prev_time = current_time;
    return;
  }

  float prev_smoothed = smoothed_distance;
  smoothed_distance   = ema(raw_dist, prev_smoothed, ALPHA);

  // 3. Speed (cm/s) — derived from smoothed distance, then smoothed again
  float raw_speed  = (smoothed_distance - prev_smoothed) / dt;
  float prev_speed = smoothed_speed;
  smoothed_speed   = ema(raw_speed, prev_speed, ALPHA);

  // 4. Acceleration (cm/s²) — derived from smoothed speed
  float acceleration = (smoothed_speed - prev_speed) / dt;

  // 5. Transmit CSV: distance,speed,acceleration
  Serial.print(smoothed_distance, 2);
  Serial.print(",");
  Serial.print(smoothed_speed, 2);
  Serial.print(",");
  Serial.println(acceleration, 2);

  // 6. Update time (no fixed delay — actual elapsed time drives dt)
  prev_time = current_time;

  // 7. Sleep for remainder of target period
  unsigned long elapsed = millis() - current_time;
  if (elapsed < LOOP_MS) delay(LOOP_MS - elapsed);
}
