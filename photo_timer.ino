#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Настройки OLED дисплея
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Пины для энкодера KY-40
#define ENCODER_CLK 19
#define ENCODER_DT 18
#define ENCODER_SW 5

// Пин для управления MOSFET (лампа)
#define LAMP_PIN 4

// Переменные для энкодера
volatile bool encoderChanged = false;
volatile int encoderDirection = 0;
int lastCLKState;
bool buttonPressed = false;
unsigned long lastButtonTime = 0;
const unsigned long debounceDelay = 50;

// Переменные таймера
int timeMinutes = 0;
int timeSeconds = 30;
bool isTimerRunning = false;
bool displayMode = false; // false = секунды, true = минуты
unsigned long timerStartTime = 0;
unsigned long totalTimerMs = 0;

// Переменные для мигания дисплея
unsigned long lastBlinkTime = 0;
bool blinkState = true;
const unsigned long blinkInterval = 500;

void setup() {
  Serial.begin(115200);
  
  // Инициализация дисплея
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("SSD1306 allocation failed"));
    for(;;);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0);
  display.println("Photo Timer v1.0");
  display.display();
  delay(2000);
  
  // Настройка пинов энкодера
  pinMode(ENCODER_CLK, INPUT_PULLUP);
  pinMode(ENCODER_DT, INPUT_PULLUP);
  pinMode(ENCODER_SW, INPUT_PULLUP);
  
  // Настройка пина лампы
  pinMode(LAMP_PIN, OUTPUT);
  digitalWrite(LAMP_PIN, LOW);
  
  // Инициализация энкодера
  lastCLKState = digitalRead(ENCODER_CLK);
  
  // Прерывания для энкодера
  attachInterrupt(digitalPinToInterrupt(ENCODER_CLK), handleEncoder, CHANGE);
  
  updateDisplay();
}

void loop() {
  handleButton();
  
  if (encoderChanged) {
    encoderChanged = false;
    updateTime();
    updateDisplay();
  }
  
  if (isTimerRunning) {
    handleTimer();
  }
  
  delay(10);
}

void IRAM_ATTR handleEncoder() {
  int currentCLKState = digitalRead(ENCODER_CLK);
  
  if (currentCLKState != lastCLKState && currentCLKState == LOW) {
    if (digitalRead(ENCODER_DT) != currentCLKState) {
      encoderDirection = 1; // По часовой стрелке
    } else {
      encoderDirection = -1; // Против часовой стрелки
    }
    encoderChanged = true;
  }
  lastCLKState = currentCLKState;
}

void handleButton() {
  if (digitalRead(ENCODER_SW) == LOW && !buttonPressed) {
    unsigned long currentTime = millis();
    if (currentTime - lastButtonTime > debounceDelay) {
      buttonPressed = true;
      lastButtonTime = currentTime;
      
      if (!isTimerRunning) {
        // Короткое нажатие - переключение режима (сек/мин)
        displayMode = !displayMode;
        updateDisplay();
      }
    }
  } else if (digitalRead(ENCODER_SW) == HIGH && buttonPressed) {
    unsigned long pressDuration = millis() - lastButtonTime;
    buttonPressed = false;
    
    if (pressDuration > 1000) {
      // Длинное нажатие - запуск/остановка таймера
      if (!isTimerRunning) {
        startTimer();
      } else {
        stopTimer();
      }
    }
  }
}

void updateTime() {
  if (isTimerRunning) return; // Не изменяем время во время работы таймера
  
  if (displayMode) {
    // Режим минут
    timeMinutes += encoderDirection;
    if (timeMinutes < 0) timeMinutes = 0;
    if (timeMinutes > 99) timeMinutes = 99;
  } else {
    // Режим секунд
    timeSeconds += encoderDirection * 5; // Шаг 5 секунд
    if (timeSeconds < 0) timeSeconds = 0;
    if (timeSeconds > 59) timeSeconds = 59;
  }
}

void startTimer() {
  if (timeMinutes == 0 && timeSeconds == 0) return;
  
  isTimerRunning = true;
  timerStartTime = millis();
  totalTimerMs = (timeMinutes * 60 + timeSeconds) * 1000;
  
  // Включаем лампу
  digitalWrite(LAMP_PIN, HIGH);
  
  Serial.println("Timer started for " + String(timeMinutes) + ":" + String(timeSeconds));
}

void stopTimer() {
  isTimerRunning = false;
  
  // Выключаем лампу
  digitalWrite(LAMP_PIN, LOW);
  
  Serial.println("Timer stopped");
  updateDisplay();
}

void handleTimer() {
  unsigned long currentTime = millis();
  unsigned long elapsedTime = currentTime - timerStartTime;
  
  if (elapsedTime >= totalTimerMs) {
    // Время истекло
    stopTimer();
    return;
  }
  
  // Обновляем дисплей каждые 100ms во время работы таймера
  static unsigned long lastDisplayUpdate = 0;
  if (currentTime - lastDisplayUpdate > 100) {
    lastDisplayUpdate = currentTime;
    updateDisplay();
  }
}

void updateDisplay() {
  display.clearDisplay();
  
  // Заголовок
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("PHOTO TIMER");
  
  // Линия разделения
  display.drawLine(0, 12, 128, 12, SSD1306_WHITE);
  
  if (isTimerRunning) {
    // Во время работы таймера показываем оставшееся время
    unsigned long elapsedTime = millis() - timerStartTime;
    unsigned long remainingTime = totalTimerMs - elapsedTime;
    
    int remainingMinutes = remainingTime / 60000;
    int remainingSeconds = (remainingTime % 60000) / 1000;
    
    display.setTextSize(2);
    display.setCursor(20, 25);
    display.printf("%02d:%02d", remainingMinutes, remainingSeconds);
    
    display.setTextSize(1);
    display.setCursor(30, 45);
    display.println("REMAINING");
    
    // Индикатор работы лампы
    display.setCursor(45, 55);
    if (millis() - lastBlinkTime > blinkInterval) {
      lastBlinkTime = millis();
      blinkState = !blinkState;
    }
    if (blinkState) {
      display.println("LAMP ON");
    }
    
  } else {
    // Режим настройки времени
    display.setTextSize(2);
    display.setCursor(20, 20);
    display.printf("%02d:%02d", timeMinutes, timeSeconds);
    
    // Показываем текущий режим редактирования
    display.setTextSize(1);
    display.setCursor(0, 40);
    if (displayMode) {
      display.println("Mode: MINUTES");
      // Подчеркиваем минуты
      display.drawLine(20, 38, 43, 38, SSD1306_WHITE);
    } else {
      display.println("Mode: SECONDS");
      // Подчеркиваем секунды
      display.drawLine(55, 38, 78, 38, SSD1306_WHITE);
    }
    
    display.setCursor(0, 50);
    display.println("Short: Mode");
    display.setCursor(0, 58);
    display.println("Long: Start");
  }
  
  display.display();
}