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

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

String inputString = "";
long totalSeconds = 0;
bool timerRunning = false;

void setup() {
  Serial.begin(baudRate);  //initializes serial communication at set baud rate bits per second
  lcd.init();              //initializes the LCD screence:
  lcd.backlight();
  showIdleMessage();
  pinMode(PIN_RELAY_1, OUTPUT);
  pinMode(PIN_RELAY_2, OUTPUT);
  pinMode(PIN_RELAY_3, OUTPUT);
  digitalWrite(PIN_RELAY_1, HIGH);
  digitalWrite(PIN_RELAY_2, HIGH);
  digitalWrite(PIN_RELAY_3, LOW);
  lcd.createChar(10, checkmark);  // Crea el carácter personalizado en la posición 10 de la memoria CGRAM del LCD
  pressurization_data = GetData();
}

void loop() {
  // put your main code here, to run repeatedly:
  char key = keypad.getKey();

  if (key) {  //lee el keypad
    if (key >= '0' && key <= '9' && !timerRunning) {
      inputString += key;
      lcd.setCursor(0, 1);
      lcd.print(inputString + " min");
    } else if (key == '#' && inputString.length() > 0 && !timerRunning) {
      // Start Timer
      totalSeconds = inputString.toInt() * 60;
      timerRunning = true;
      lcd.clear();
    } else if (key == '*') {  // reinicia
      // Reset
      resetTimer();
    }
  }

  if (timerRunning) {
    runTimer();
  }
  pressureValue = analogRead(pressureInput);                                                                   //reads value from input pin and assigns to variable
  pressureValue = ((pressureValue - pressureZero) * pressuretransducermaxPSI) / (pressureMax - pressureZero);  //conversion equation to convert analog reading to psi
  // Serial.print(pressureValue, 1);                                                                              //prints value from previous line to serial
  // Serial.println("psi");                                                                                       //prints label to serial
  lcd.setCursor(9, 1);                                                                                         //sets cursor to column 0, row 1
  lcd.print(pressureValue, 1);                                                                                 //prints pressure value to lcd screen, 1 digit on float
  lcd.print("psi");                                                                                            //prints label after value
  lcd.print("   ");                                                                                            //to clear the display after large values or negatives
  //delay(sensorreadDelay); //delay in milliseconds between read values
}

void runTimer() {
  if (totalSeconds >= 0) {
    int displayMin = totalSeconds / 60;
    int displaySec = totalSeconds % 60;
    ShowPressureTimer(displaySec, displayMin);

    if (pressureValue >= 160) {
      ApagarMotor();
    }

    if (totalSeconds == 0) {
      ShowData(pressureValue);
    } else {
      delay(1000);  // Wait 1 second
      totalSeconds--;
    }
  }
}

void showIdleMessage() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Minutos bomba:");
  lcd.setCursor(0, 1);
  lcd.print("_");
}

void resetTimer() {
  timerRunning = false;
  inputString = "";
  showIdleMessage();
}

void ShowPressureTimer(int displaySec, int displayMin) {

  lcd.setCursor(0, 0);
  lcd.print("Tiempo restante:");
  lcd.setCursor(0, 1);

  // Formatting: adds a leading zero if seconds < 10
  if (displayMin < 10) lcd.print("0");
  lcd.print(displayMin);
  lcd.print(":");
  if (displaySec < 10) lcd.print("0");
  lcd.print(displaySec);
  lcd.setCursor(9, 1);          //sets cursor to column 0, row 1
  lcd.print(pressureValue, 1);  //prints pressure value to lcd screen, 1 digit on float
  lcd.print("psi");             //prints label after value
  lcd.print("   ");             //to clear the display after large values or negatives
                                //lcd.print("          ");
}

void ShowData(float pressureValue) {
  lcd.setCursor(0, 1);
  lcd.print("APAGANDO");
  lcd.setCursor(9, 1);          //sets cursor to column 0, row 1
  lcd.print(pressureValue, 1);  //prints pressure value to lcd screen, 1 digit on float
  lcd.print("psi");             //prints label after value
  lcd.print("   ");             //to clear the display after large values or negatives
  timerRunning = false;
}

void PrenderMotor() {
  digitalWrite(PIN_RELAY_1, LOW);
  digitalWrite(PIN_RELAY_2, LOW);
  digitalWrite(PIN_RELAY_3, HIGH);
  delay(250);
  digitalWrite(PIN_RELAY_2, HIGH);
  digitalWrite(PIN_RELAY_3, LOW);
}

void ApagarMotor() {
  digitalWrite(PIN_RELAY_1, HIGH);
  digitalWrite(PIN_RELAY_2, HIGH);
  digitalWrite(PIN_RELAY_3, LOW);
  delay(250);
  digitalWrite(PIN_RELAY_2, LOW);
  digitalWrite(PIN_RELAY_3, HIGH);
}

void ConteoPresion(float pressureValue) {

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

  Serial.print("Tiempo presurizacion: ");
  Serial.print(data.time);

  int engine_time_parse = 0;
  while(engine_time_parse == 0) {
    delay(100);
    engine_time_parse = GetEngineTime();
  }
  data.engineTime = engine_time_parse;

  Serial.print("Tiempo de encendido: ");
  Serial.print(data.engineTime);
  return data;
}

// Función para obtener la presión ingresada por el usuario a través del keypad. Solo se aceptan valores entre 140 y 160 psi.
float GetPressure() {
  lcd.setCursor(0, 0);
  lcd.print("Presion final: ");
  inputString = GetInput("psi");

  if (inputString.toFloat() > 160 || inputString.toFloat() < 140) {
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
  lcd.print("Tiempo presurizacion: ");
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
  lcd.print("Tiempo de encendido: ");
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