/* TESTE DE BANCADA DO SERVO
   ATENCAO: remova fisicamente o braco da cancela do eixo do servo antes de usar.
   Este sketch nao controla sensores, MQTT ou uma cancela montada.
*/
#include <ESP32Servo.h>

#define SERVO_PIN 26
#define ANGULO_ABERTO 0
#define ANGULO_FECHADO 90

Servo servo;

void setup() {
  Serial.begin(115200);
  servo.setPeriodHertz(50);
  servo.attach(SERVO_PIN, 500, 2400);
  servo.write(ANGULO_ABERTO);
  Serial.println("TESTE DE BANCADA: braco mecanico deve estar removido.");
  Serial.println("Digite O para 0 graus ou F para 90 graus.");
}

void loop() {
  if (!Serial.available()) return;
  char c = (char)toupper(Serial.read());
  if (c == 'O') {
    servo.write(ANGULO_ABERTO);
    Serial.println("Servo comandado para 0 graus.");
  } else if (c == 'F') {
    servo.write(ANGULO_FECHADO);
    Serial.println("Servo comandado para 90 graus.");
  }
}
