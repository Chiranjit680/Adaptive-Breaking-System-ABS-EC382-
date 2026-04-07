// ── Tuning constants ─────────────────────────────────────────
const float ALPHA   = 0.2;
const unsigned long LOOP_MS = 100;  // 10 Hz
const float MIN_DT  = 0.001;

// ── State ────────────────────────────────────────────────────
float smoothed_distance = -1.0;
float smoothed_speed    = 0.0;
unsigned long prev_time = 0;

// ── Simulated distance generator ─────────────────────────────
float simulatedDistance() {
  static float d = 100.0;  // start at 100 cm

  // simulate motion (object moving randomly)
  float change = random(-5, 6);  // -5 to +5 cm
  d += change;

  // clamp values
  if (d < 20) d = 20;
  if (d > 200) d = 200;

  return d;
}

// ── EMA ──────────────────────────────────────────────────────
float ema(float new_val, float prev_val, float alpha) {
  return alpha * new_val + (1.0 - alpha) * prev_val;
}

// ── Setup ────────────────────────────────────────────────────
void setup() {
  Serial.begin(9600);

  randomSeed(analogRead(A0));  // randomness
  prev_time = millis();
}

// ── Loop ─────────────────────────────────────────────────────
void loop() {
  unsigned long current_time = millis();
  float dt = (current_time - prev_time) / 1000.0;

  if (dt < MIN_DT) return;

  // 1. Get simulated distance
  float raw_dist = simulatedDistance();

  // 2. Initialize first value
  if (smoothed_distance < 0) {
    smoothed_distance = raw_dist;
    prev_time = current_time;
    return;
  }

  float prev_smoothed = smoothed_distance;
  smoothed_distance   = ema(raw_dist, prev_smoothed, ALPHA);

  // 3. Speed
  float raw_speed  = (smoothed_distance - prev_smoothed) / dt;
  float prev_speed = smoothed_speed;
  smoothed_speed   = ema(raw_speed, prev_speed, ALPHA);

  // 4. Acceleration
  float acceleration = (smoothed_speed - prev_speed) / dt;

  // 5. Send CSV → Python compatible
  Serial.print(abs(smoothed_distance), 2);
  Serial.print(",");
  Serial.print(abs(smoothed_speed), 2);
  Serial.print(",");
  Serial.println(abs(acceleration), 2);

  prev_time = current_time;

  // Maintain loop timing
  unsigned long elapsed = millis() - current_time;
  if (elapsed < LOOP_MS) delay(LOOP_MS - elapsed);
}