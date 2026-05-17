#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>

struct PressurizationData {
  int time;
  float pressure;
  int engineTime;
};

PressurizationData pressurization_data;

const int pressureInput = A0;              //select the analog input pin for the pressure transducer
const int pressureZero = 102.4;            //analog reading of pressure transducer at 0psi
const int pressureMax = 921.6;             //analog reading of pressure transducer at 100psi
const int pressuretransducermaxPSI = 200;  //psi value of transducer being used
const int baudRate = 9600;                 //constant integer to set the baud rate for serial monitor
const int sensorreadDelay = 250;           //constant integer to set the sensor read delay in milliseconds

#define PIN_RELAY_1 10  //define el primer pin del
#define PIN_RELAY_2 11  //define el primer pin del
#define PIN_RELAY_3 12  //define el primer pin del


float pressureValue = 0;  //variable to store the value coming from the pressure transducer

LiquidCrystal_I2C lcd(0x27, 20, 2);  //sets the LCD I2C communication address; format(address, columns, rows)

const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  { '1', '2', '3', 'A' },
  { '4', '5', '6', 'B' },
  { '7', '8', '9', 'C' },
  { '*', '0', '#', 'D' }
};

byte rowPins[ROWS] = { 9, 8, 7, 6 };
byte colPins[COLS] = { 5, 4, 3, 2 };

// Icono de checkmark para indicar datos ingresados correctamente
byte checkmark[8] = {
    B00000,
    B00001,
    B00010,
    B10100,
    B10000,
    B01000,
    B00000,
    B00000};
byte downArrow[8] = {
    0b00100, //   *
    0b00100, //   *
    0b00100, //   *
    0b00100, //   *
    0b10101, // * * *
    0b01110, //  ***
    0b00100  //   *
};
byte upArrow[8] = {
    B00100, //   *
    B01110, //  ***
    B10101, // * * *
    B00100, //   *
    B00100, //   *
    B00100, //   *
    B00100  //   *
};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

String inputString = "";
long totalPressureTime = 0; // Conteo de tiempo total que la madera ha estado bajo presión entre 140 y 160 psi
bool isEngineOn = false; // bool para saber si el motor se encuentra encendido o apagado
bool pressureThresholdReached = false; // si se llegó al umbral de presión establecido por el usuario
bool intermittentEngineStart = true; // si el motor debe apagarse y prenderse intermitentemente 
bool startCountDown = false; // bool de uitlidad separado de ThresholdReached para condiciones que necesiten seguir corriendo despues de llegar al umbral
bool cycleTimers = false; // bool de utilidad para alternar displays de temporizadores y cronometros
int updateTime(int time, bool countingDown = true); // función prototipo. hay que ignorar el mensaje de error, el programa no quiere correr sin esta declaracion.
int engineRunningTime;
int pressureRunningTime = 0;
int pressureDisplayTime;
int displayCycleTimer = 0;

void setup() {
  Serial.begin(baudRate);  //initializes serial communication at set baud rate bits per second
  lcd.init();              //initializes the LCD screence:
  lcd.backlight();
  pinMode(PIN_RELAY_1, OUTPUT);
  pinMode(PIN_RELAY_2, OUTPUT);
  pinMode(PIN_RELAY_3, OUTPUT);
  digitalWrite(PIN_RELAY_1, HIGH);
  digitalWrite(PIN_RELAY_2, HIGH);
  digitalWrite(PIN_RELAY_3, LOW);
  lcd.createChar(10, checkmark);  // Crea el carácter personalizado en la posición 10 de la memoria CGRAM del LCD
  lcd.createChar(11, downArrow);  // Crea el carácter personalizado en la posición 11 de la memoria CGRAM del LCD
  lcd.createChar(12, upArrow);    // Crea el carácter personalizado en la posición 12 de la memoria CGRAM del LCD
  showIdleMessage();
  if (isEngineOn)  {
    EngineShutdown();
    isEngineOn = false;
  }
  pressurization_data = GetData();
  // pressurization_data.engineTime = 10; //debug
  // pressureValue = 130; //debug
  EngineStart();  
  engineRunningTime = pressurization_data.engineTime;
  pressureDisplayTime = pressurization_data.time;
  startCountDown = false;
}

void loop() {
  lcd.clear();
  runTimers(engineRunningTime, pressureRunningTime, pressureDisplayTime);  

  ReadPressure(); //Lee la presión y la guarda en pressureValue

  if (engineRunningTime > 0) {
    engineRunningTime = updateTime(engineRunningTime);
  } else {
    if (intermittentEngineStart) {
      isEngineOn ? EngineShutdown() : EngineStart(); // Si el motor está encendido, se apaga. Si está apagado, se enciende.
      engineRunningTime = pressurization_data.engineTime;
    }
  }

  if (pressureValue >= pressurization_data.pressure) {
    startCountDown = true;
  }

  if (startCountDown && pressureDisplayTime > 0) {
    pressureDisplayTime = updateTime(pressureDisplayTime);
  }

  if (pressureValue > 140) {
    // aqui un detalle: el cronometro se reinicia, y no vuelve a contar hasta que se alcance el umbral de presión nuevamente.
    // si se desea que el cronometro reinicie y siga corriendo aunque se haya alcanzado el umbral solo una vez, hay que cambiar el condicional a startCountdown envez de pressureThresholdReached
    if (pressureThresholdReached) {
      pressureRunningTime = updateTime(pressureRunningTime, false);
    }    
  }

  CheckPressure(pressureValue); //Revisa la presión y apaga el motor si se alcanza el umbral. También resetea el cronometro de presión y el de motor para que vuelvan a contar si se vuelve a alcanzar el umbral después de haberlo alcanzado una vez.
  delay(1000);

  if (startCountDown) {
    displayCycleTimer += 1000;
  }

  if (displayCycleTimer >= 3000) { // Actualiza el timer de presión cada 3 segundos para no sobrecargar el display
    displayCycleTimer = 0;
    cycleTimers = !cycleTimers; // Alterna entre mostrar el timer de presión y el mensaje de "Subiendo..." cada 5 segundos
  }

  if (pressureValue <= 140 && pressureThresholdReached) {
    totalPressureTime += pressureRunningTime;
    if (totalPressureTime < pressurization_data.time) {
      pressureRunningTime = 0;      
      pressureThresholdReached = false;
      engineRunningTime = pressurization_data.engineTime;
      if (!isEngineOn) EngineStart();
      if (!intermittentEngineStart) intermittentEngineStart = true;      
    } else {
      setup(); // Si la presión baja de 140 psi después de haber alcanzado el umbral, se reinicia el programa para permitir ingresar nuevos datos.
    }
  }
}

int updateTime (int time, bool countingDown = true) {
  return countingDown ? (time -= 1 ) : (time += 1); // decrease time by 1 second
}

void ShowCurrentEngineTimer(String time, bool status, bool thresholdReached = false) {
  lcd.setCursor(0, 0);
  lcd.print("Bomba:" + time + (status ? " ON " : " OFF"));
  String pressure = String(pressureValue, 1) + "psi" + " | " + char(thresholdReached ? (char)11 : (char)12);
  lcd.setCursor(0, 1);
  lcd.print(pressure);
}

void ShowPressureTimer(String displayTime, String runningTime, bool thresholdReached = false) {  
  String pressure = String(pressureValue, 1) + "psi" + " | " + (char)12;
  lcd.setCursor(0, 0);
  lcd.print("Restante: " + displayTime);  
  if (thresholdReached) {
    lcd.setCursor(0, 1);
    lcd.print("Optimo: " + runningTime);
  } else {
    lcd.setCursor(0, 1);
    lcd.print(pressure);
  }
}

void runTimers(int engineRunningTime, int pressureRunningTime, int pressureDisplayTime)
{
  int engineDisplaySec = engineRunningTime % 60;     // display de segundos (0-59)
  int engineDisplayMin = engineRunningTime / 60;     // display de minutos (0-X)
  int pressureDisplaySec = pressureDisplayTime % 60; // display de segundos (0-59)
  int pressureDisplayMin = pressureDisplayTime / 60; // display de minutos (0-X)
  int pressureRunningSec = pressureRunningTime % 60; // display de segundos (0-59)
  int pressureRunningMin = pressureRunningTime / 60; // display de minutos (0-X)

  char engineTimeStr[6];
  sprintf(engineTimeStr, "%d:%02d", engineDisplayMin, engineDisplaySec);

  char pressureTimeStr[6];
  sprintf(pressureTimeStr, "%d:%02d", pressureDisplayMin, pressureDisplaySec);

  char runningTimeStr[6];
  sprintf(runningTimeStr, "%d:%02d", pressureRunningMin, pressureRunningSec);

  if (cycleTimers) {
    ShowPressureTimer(pressureTimeStr, runningTimeStr, pressureThresholdReached);
  } else {
    ShowCurrentEngineTimer(engineTimeStr, isEngineOn, pressureThresholdReached);    
  }
}

void EngineStart() {
  digitalWrite(PIN_RELAY_1, LOW);
  digitalWrite(PIN_RELAY_2, LOW);
  digitalWrite(PIN_RELAY_3, HIGH);
  delay(250);
  digitalWrite(PIN_RELAY_2, HIGH);
  digitalWrite(PIN_RELAY_3, LOW);
  isEngineOn = true;
}

void EngineShutdown() {
  digitalWrite(PIN_RELAY_1, HIGH);
  digitalWrite(PIN_RELAY_2, HIGH);
  digitalWrite(PIN_RELAY_3, LOW);
  delay(250);
  digitalWrite(PIN_RELAY_2, LOW);
  digitalWrite(PIN_RELAY_3, HIGH);
  isEngineOn = false;
}

void CheckPressure(float pressureValue) {
  if (pressureValue >= pressurization_data.pressure) {
    pressureThresholdReached = true;
    EngineShutdown();
    intermittentEngineStart = false;
  }
}

PressurizationData GetData() {  
  PressurizationData data;

  float pressure_parse = 0;
  // Mientras no se ingrese una presión válida, se seguirá pidiendo la presión final. Solo se aceptan valores entre 140 y 160 psi.
  while (pressure_parse == 0) {
    delay(100);
    pressure_parse = GetPressure();
  }
  data.pressure = pressure_parse;
  // Imprime la presión final ingresada en consola
  Serial.print("Presion final: ");
  Serial.print(data.pressure);

  int time_parse = 0;
  while(time_parse == 0) {
    delay(100);
    time_parse = GetTime();
  }
  data.time = time_parse;

  Serial.print("Tiempo presion: ");
  Serial.print(data.time);

  int engine_time_parse = 0;
  while(engine_time_parse == 0) {
    delay(100);
    engine_time_parse = GetEngineTime();
  }
  data.engineTime = engine_time_parse;

  Serial.print("Tiempo de motor: ");
  Serial.print(data.engineTime);
  return data;
}

// Función para obtener la presión ingresada por el usuario a través del keypad. Solo se aceptan valores entre 140 y 160 psi.
float GetPressure() {
  lcd.setCursor(0, 0);
  lcd.print("Presion final: ");
  inputString = GetInput("psi");

  if (inputString.toFloat() > 160 || inputString.toFloat() <= 140) {
    inputString = "";
    lcd.setCursor(0, 1);
    lcd.print("SOLO 140-160 PSI");
    delay(1000);
    lcd.clear();
    return 0;
  } else {
    lcd.setCursor(0, 1);
    lcd.setCursor(14, 1);
    lcd.write(10); // muestra el icono de checkmark para indicar que la presión fue ingresada correctamente
    delay(1000);
    lcd.clear();
    return inputString.toFloat();
  }
}

int GetTime() {
  lcd.setCursor(0, 0);
  lcd.print("Tiempo presion: ");
  inputString = GetInput("min");
  
  if (inputString.toInt() > 15 || inputString.toInt() < 1) {
    inputString = "";
    lcd.setCursor(0, 1);
    lcd.print("SOLO 1-15 MIN");
    delay(1000);
    lcd.clear();
    return 0;
  } else {
    lcd.setCursor(0, 1);
    lcd.setCursor(14, 1);
    lcd.write(10); // muestra el icono de checkmark para indicar que la presión fue ingresada correctamente
    delay(1000);
    lcd.clear();
    return inputString.toInt() * 60;
  }
}

int GetEngineTime() {
  lcd.setCursor(0, 0);
  lcd.print("Tiempo de motor: ");
  inputString = GetInput("min");

  if (inputString.toInt() > 4 || inputString.toInt() < 3) {
    inputString = "";
    lcd.setCursor(0, 0);
    lcd.print("SOLO 3-4 MIN");
    delay(1000);
    lcd.setCursor(0, 0);
    lcd.clear();
    return 0;
  } else {
    lcd.setCursor(0, 1);
    lcd.setCursor(14, 1);
    lcd.write(10); // muestra el icono de checkmark para indicar que la presión fue ingresada correctamente
    delay(1000);
    lcd.clear();
    return inputString.toInt() * 60;
  }
}

String GetInput(String valueType) {
  inputString = "";
  char key = '\0';
  while (key != '#')
  {
    key = keypad.getKey();
    if (key == '*') {
      inputString = "";
      lcd.setCursor(0, 1);
      lcd.print("                      ");
    }
    if (key >= '0' && key <= '9') {
      inputString += key;
      lcd.setCursor(0, 1);
      lcd.print(inputString + String(" ") + String(valueType));
    }
  }
  return inputString;
}

void showIdleMessage() {
  long timeCount = 0; // Conteo sin usar delay
  bool showFirstMessage = true;
  while (keypad.getKey() != 'A') {    
    if (timeCount >= 300000) {
      timeCount = 0;
    }
    if (timeCount == 0) { // Cambia de mensaje
      if (showFirstMessage) {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Presione 'A'");
        lcd.setCursor(0, 1);
        lcd.print("para iniciar");
        showFirstMessage = false;
      } else {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Prev: " + String(pressurization_data.time / 60) + " min");
        lcd.setCursor(0, 1);
        lcd.print("Total: " + String(totalPressureTime / 60) + ":" + String(totalPressureTime % 60) + " min");
        showFirstMessage = true;
      }
    }
    timeCount += 1;
  }
  timeCount = 0;
  lcd.clear();
}

// Función de prueba para levantar presión
void ReadPressure() {
  int value = analogRead(pressureInput);                                                                  // reads value from input pin and assigns to variable
  pressureValue = ((value - pressureZero) * pressuretransducermaxPSI) / (pressureMax - pressureZero); // conversion equation to convert analog reading to psi
  
  //debug para simular la presión subiendo y bajando
  // !pressureThresholdReached ? ( isEngineOn ? pressureValue += 1 : pressureValue -= 0.1) : (pressureValue -= 1); 
}