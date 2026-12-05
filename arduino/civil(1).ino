/*
  Scanner de nuvem de pontos (pan/tilt) com HC-SR04 - Arduino Nano (ATmega328P)

  Varredura: pan  = ±60° (horizontal, MG995)
             tilt = ±60° (vertical,   SG90)

  Dois modos de aquisição:
    STREAM  (serial 's') : alta resolução, cada ponto é enviado ao PC na hora.
                           O Nano NÃO guarda nada -> PC precisa ficar conectado.
    EEPROM  (botão ou 'm'): resolução menor, os pontos ficam gravados na EEPROM
                           (1 KB, sobrevive a reset/desligamento). Depois é só
                           conectar o PC e mandar 'd' (ou segurar o botão).

  Comandos pela serial (115200 baud, picocom):
    s = varredura em streaming      m = varredura gravando na EEPROM
    d = descarregar EEPROM          c = teste de calibração dos servos
    x = abortar varredura           h = ajuda

  Botão (D7 -> GND, usa pull-up interno):
    clique curto  = iniciar varredura (EEPROM) / abortar se estiver varrendo
    clique longo  = (>1,5 s) despejar EEPROM na serial

  Formato de saída (CSV):  pan_deg,tilt_deg,dist_mm
    pan_deg / tilt_deg são relativos ao centro (0 = sensor de frente para a parede)
    dist_mm = -1 quando não houve eco
    Linhas começando com '#' são comentários.
*/

#include <Servo.h>
#include <EEPROM.h>

// ---------------- Pinos ----------------
const uint8_t PIN_TRIG       = 5;
const uint8_t PIN_ECHO       = 4;
const uint8_t PIN_SERVO_PAN  = 2;   // horizontal (MG995)
const uint8_t PIN_SERVO_TILT = 3;   // vertical   (SG90)
const uint8_t PIN_BUZZER     = 6;
const uint8_t PIN_BTN        = 7;

// ---------------- Geometria / calibração ----------------
// Ângulo de servo que deixa o sensor olhando reto para a frente.
// Ajuste fino se a montagem mecânica ficar torta (use o comando 'c').
const int PAN_CENTER  = 90;
const int TILT_CENTER = 90;
// Troque para -1 se o sentido físico estiver invertido.
// Convenção da saída: pan + = horário (visto de cima), tilt + = para cima.
const int PAN_DIR  = 1;
const int TILT_DIR = 1;
const int RANGE_DEG = 60;           // varre de -60° a +60° nos dois eixos

// ---------------- Resolução ----------------
// OBS: o feixe do HC-SR04 tem ~15° de abertura, então passos menores que
// ~3° só "suavizam" os dados, não trazem detalhe novo.
const uint8_t STEP_STREAM = 3;      // 41 x 41 = 1681 pontos
const uint8_t STEP_STORE  = 6;      // 21 x 21 =  441 pontos (cabe na EEPROM)

// ---------------- Tempos ----------------
const unsigned long SETTLE_PAN_MS  = 50;    // espera o servo pan assentar a cada ponto
const unsigned long SETTLE_TILT_MS = 200;   // espera ao mudar de linha
const unsigned long ECHO_TIMEOUT_US = 25000UL; // ~4,3 m
const uint8_t  N_SAMPLES     = 3;           // mediana de N leituras por ponto
const unsigned long SAMPLE_GAP_MS = 20;     // intervalo entre leituras (deixa ecos morrerem)
const unsigned long LONG_PRESS_MS = 1500;

// Velocidade do som em m/s (343 a 20 °C; ~ +0,6 m/s por °C). Ajuste se precisar.
const uint16_t SOUND_MS = 343;

// ---------------- EEPROM ----------------
const uint8_t  EE_MAGIC     = 0xA7;
const uint16_t EE_MAGIC_ADDR = 0;
const uint16_t EE_N_ADDR     = 1;   // pontos por eixo
const uint16_t EE_STEP_ADDR  = 2;   // passo em graus
const uint16_t EE_DATA       = 8;   // dados: uint16 por ponto (mm), 0xFFFF = sem eco
const uint16_t NO_ECHO       = 0xFFFF;

constexpr uint16_t N_STORE = (2 * RANGE_DEG) / STEP_STORE + 1;
static_assert(EE_DATA + 2UL * N_STORE * N_STORE <= 1024,
              "Grade da EEPROM grande demais: aumente STEP_STORE");

Servo servoPan, servoTilt;
bool servosAtivos = false;

// =====================================================================
//  Buzzer
// =====================================================================
void beep(uint16_t freq, uint16_t ms) {
  tone(PIN_BUZZER, freq, ms);
  delay(ms + 30);
}
void beepInicio() { beep(1500, 80); }
void beepFim()    { beep(1800, 150); beep(2200, 150); beep(2600, 150); beep(2600, 600); }
void beepAborta() { beep(500, 200); beep(500, 200); }
void beepErro()   { beep(300, 700); }

// =====================================================================
//  Servos
// =====================================================================
void setPan(int rel)  { servoPan.write(PAN_CENTER   + PAN_DIR  * rel); }
void setTilt(int rel) { servoTilt.write(TILT_CENTER + TILT_DIR * rel); }

void servosLigar() {
  if (servosAtivos) return;
  servoPan.attach(PIN_SERVO_PAN);
  servoTilt.attach(PIN_SERVO_TILT);
  setPan(0);
  setTilt(0);
  servosAtivos = true;
  delay(500);
}

// Volta ao centro e solta os servos (evita tremor e consumo parado)
void servosDesligar() {
  setPan(0);
  setTilt(0);
  delay(600);
  servoPan.detach();
  servoTilt.detach();
  servosAtivos = false;
}

// =====================================================================
//  Sensor
// =====================================================================
uint16_t pingMm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(4);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long us = pulseIn(PIN_ECHO, HIGH, ECHO_TIMEOUT_US);
  if (us == 0) return NO_ECHO;

  uint32_t mm = (uint32_t)us * SOUND_MS / 2000UL;   // ida e volta
  if (mm < 20 || mm > 4000) return NO_ECHO;         // fora da faixa do HC-SR04
  return (uint16_t)mm;
}

// Mediana de N_SAMPLES leituras válidas (reduz muito o ruído do HC-SR04)
uint16_t medirMm() {
  uint16_t v[N_SAMPLES];
  uint8_t k = 0;
  for (uint8_t i = 0; i < N_SAMPLES; i++) {
    uint16_t d = pingMm();
    if (d != NO_ECHO) v[k++] = d;
    if (i < N_SAMPLES - 1) delay(SAMPLE_GAP_MS);
  }
  if (k == 0) return NO_ECHO;
  for (uint8_t i = 1; i < k; i++) {                 // ordenação por inserção
    uint16_t x = v[i];
    int8_t j = i - 1;
    while (j >= 0 && v[j] > x) { v[j + 1] = v[j]; j--; }
    v[j + 1] = x;
  }
  return v[k / 2];
}

// =====================================================================
//  Botão e interrupção da varredura
// =====================================================================
void esperarSoltar() {
  while (digitalRead(PIN_BTN) == LOW) {}
  delay(40);
}

// 0 = nada, 1 = clique curto, 2 = clique longo
uint8_t lerBotao() {
  if (digitalRead(PIN_BTN) != LOW) return 0;
  delay(30);                                   // debounce
  if (digitalRead(PIN_BTN) != LOW) return 0;
  unsigned long t0 = millis();
  while (digitalRead(PIN_BTN) == LOW) {
    if (millis() - t0 >= LONG_PRESS_MS) {
      beep(2000, 80);                          // avisa que o clique longo foi reconhecido
      esperarSoltar();
      return 2;
    }
  }
  delay(40);
  return 1;
}

bool abortPedido() {
  bool abortar = false;
  while (Serial.available()) {
    if (Serial.read() == 'x') abortar = true;
  }
  if (digitalRead(PIN_BTN) == LOW) {
    delay(30);
    if (digitalRead(PIN_BTN) == LOW) {
      abortar = true;
      esperarSoltar();
    }
  }
  return abortar;
}

// =====================================================================
//  Saída
// =====================================================================
void imprimirPonto(int pan, int tilt, uint16_t d) {
  Serial.print(pan);
  Serial.print(',');
  Serial.print(tilt);
  Serial.print(',');
  if (d == NO_ECHO) Serial.println(-1);
  else              Serial.println(d);
}

void imprimirCabecalho(const __FlashStringHelper *modo, uint8_t step, uint16_t total) {
  Serial.print(F("# inicio modo="));
  Serial.print(modo);
  Serial.print(F(" passo="));
  Serial.print(step);
  Serial.print(F(" pontos="));
  Serial.println(total);
  Serial.println(F("pan_deg,tilt_deg,dist_mm"));
}

// =====================================================================
//  Varredura
// =====================================================================
void varredura(bool gravar) {
  const uint8_t step = gravar ? STEP_STORE : STEP_STREAM;
  const uint8_t n = (2 * RANGE_DEG) / step + 1;      // pontos por eixo

  if (gravar) EEPROM.update(EE_MAGIC_ADDR, 0);       // invalida dados antigos

  beepInicio();
  imprimirCabecalho(gravar ? F("eeprom") : F("stream"), step, (uint16_t)n * n);

  servosLigar();
  setPan(-RANGE_DEG);
  setTilt(-RANGE_DEG);                               // começa embaixo, à esquerda
  delay(1000);

  unsigned long t0 = millis();
  uint16_t validos = 0;
  bool abortado = false;

  for (uint8_t r = 0; r < n && !abortado; r++) {
    int tilt = -RANGE_DEG + r * step;
    setTilt(tilt);
    delay(SETTLE_TILT_MS);

    for (uint8_t c = 0; c < n; c++) {
      // zigue-zague: linhas pares vão da esquerda p/ direita, ímpares voltam
      uint8_t col = (r % 2 == 0) ? c : (n - 1 - c);
      int pan = -RANGE_DEG + col * step;

      setPan(pan);
      delay(SETTLE_PAN_MS);
      uint16_t d = medirMm();
      if (d != NO_ECHO) validos++;

      if (gravar) EEPROM.put(EE_DATA + 2 * (r * n + col), d);
      else        imprimirPonto(pan, tilt, d);

      if (abortPedido()) { abortado = true; break; }
    }

    if (gravar) {                                    // progresso (útil se o PC estiver ligado)
      Serial.print(F("# linha "));
      Serial.print(r + 1);
      Serial.print('/');
      Serial.println(n);
    }
  }

  servosDesligar();

  if (abortado) {
    Serial.println(F("# abortado"));
    beepAborta();
    return;
  }

  if (gravar) {
    EEPROM.update(EE_N_ADDR, n);
    EEPROM.update(EE_STEP_ADDR, step);
    EEPROM.update(EE_MAGIC_ADDR, EE_MAGIC);          // só vale depois de terminar tudo
  }

  Serial.print(F("# fim pontos="));
  Serial.print((uint16_t)n * n);
  Serial.print(F(" validos="));
  Serial.print(validos);
  Serial.print(F(" tempo_s="));
  Serial.println((millis() - t0) / 1000UL);
  if (gravar) Serial.println(F("# dados na EEPROM: envie 'd' para descarregar"));

  beepFim();
}

// Despeja a EEPROM na serial no mesmo formato do streaming
void descarregar() {
  if (EEPROM.read(EE_MAGIC_ADDR) != EE_MAGIC) {
    Serial.println(F("# EEPROM vazia ou varredura incompleta"));
    beepErro();
    return;
  }
  uint8_t n    = EEPROM.read(EE_N_ADDR);
  uint8_t step = EEPROM.read(EE_STEP_ADDR);
  if (n == 0 || step == 0 || EE_DATA + 2UL * n * n > EEPROM.length()) {
    Serial.println(F("# cabecalho da EEPROM invalido"));
    beepErro();
    return;
  }

  imprimirCabecalho(F("eeprom"), step, (uint16_t)n * n);
  for (uint8_t r = 0; r < n; r++) {
    for (uint8_t c = 0; c < n; c++) {
      uint16_t d;
      EEPROM.get(EE_DATA + 2 * (r * n + c), d);
      imprimirPonto(-RANGE_DEG + c * step, -RANGE_DEG + r * step, d);
    }
  }
  Serial.print(F("# fim pontos="));
  Serial.println((uint16_t)n * n);
  beep(1800, 120);
}

// Passa pelo centro e pelos 4 cantos para conferir sentido e limites mecânicos
void calibrar() {
  Serial.println(F("# calibracao: centro, depois 4 cantos (pan,tilt)"));
  servosLigar();
  const int pos[5][2] = { {0, 0}, {-RANGE_DEG, -RANGE_DEG}, {RANGE_DEG, -RANGE_DEG},
                          {RANGE_DEG, RANGE_DEG}, {-RANGE_DEG, RANGE_DEG} };
  for (uint8_t i = 0; i < 5; i++) {
    Serial.print(F("# pan="));  Serial.print(pos[i][0]);
    Serial.print(F(" tilt="));  Serial.println(pos[i][1]);
    setPan(pos[i][0]);
    setTilt(pos[i][1]);
    delay(1500);
  }
  servosDesligar();
  Serial.println(F("# calibracao concluida"));
}

void ajuda() {
  Serial.println(F("# s=stream  m=grava EEPROM  d=descarrega  c=calibra  x=aborta  h=ajuda"));
  Serial.println(F("# botao: curto=varre(EEPROM)/aborta, longo=descarrega"));
}

// =====================================================================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BTN, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_TRIG, LOW);

  Serial.println(F("# scanner 3D pronto"));
  ajuda();
  beep(1200, 60);
}

void loop() {
  if (Serial.available()) {
    switch (Serial.read()) {
      case 's': varredura(false); break;
      case 'm': varredura(true);  break;
      case 'd': descarregar();    break;
      case 'c': calibrar();       break;
      case 'h': ajuda();          break;
      default: break;             // ignora \r, \n, etc.
    }
  }

  switch (lerBotao()) {
    case 1: varredura(true); break;
    case 2: descarregar();   break;
    default: break;
  }
}
