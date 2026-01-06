#include <EEPROM.h>
#define ENC_A 2  // определение канала А энкодера
#define ENC_B 3  // определение канала В энкодера


int anodPins[] = {A0, A1, A2, A3};                        // Задаем пины для кажого разряда
int segmentsPins[] = {4, 5, 6, 7, 8, 9, 10, 12};          //Задаем пины для каждого сегмента (из 7 + 1(точка))
volatile bool p0, p1;                   // переменные для энкодера
volatile bool flag;                     // Флаг напралвения энкодера
volatile float counter_enc;             //первичное значение энкодера
volatile float counter2;                //значение кол-ва нажатий кнопки F1
volatile float counter3;                //значение сконвертированного энкодера в длину
int counter4 = 10;                      //значение коэффициента конвертирования энкодера в длину
volatile float counter5;                //значение кол-ва нажатий кнопки F2
volatile float encoder_pitch;           //значение длины на 1 отсчет энкодера
float lengh_wheel = 62.10;              //длина окружности колеса энкодера, ММ
int encoder_count = 96;                 //кол-во шагов энкодера * 4 (за счет детектирования каждого фронта и спада)
const int buttonPin_F2 = A4;            //подключение кнопки RST
const int buttonPin_F1 = A5;            //подключение кнопки MODE
int buttonState_F2 = 0;                 //состояние пноки RST
int buttonState_F1 = 0;                 //состояние кнопки MODE
const int fil_det_out = 11;             //выход датчика филамента
const int analogInPin = A6;             //вход датчика филамента
int fil_det_analog = 0;                 //регистр записи аналогового значения датчика филамента
int fil_det_digital = 0;                //регистр записи цифрового значения датчика филамента
const int LED_cmeters = 13;             // светодиод сантиметров
float counter_enc_read;
unsigned long timing_dislay;            //задержка для дисплея по переключению сегментов (яркость)
unsigned long timing_but_F1;            //задержка для функциональной кнопки 1
unsigned long timing_but_F2;            //задержка для функциональной кнопки 2
unsigned long timing_analogIN;          //задержка для аналогового измерения наличия филамента


//определение значение числа энкодера
void pollEnc(bool e0, bool e1) {
    if (p0 ^ p1 ^ e0 ^ e1) {
        (p1 ^ e0) ? ++counter_enc : --counter_enc;
        flag = 1;
        p0 = e0;
        p1 = e1;
    }
    
}

void isrA() {
    pollEnc(!p0, p1);
}
void isrB() {
    pollEnc(p0, !p1);
}


void setup() {

  EEPROM.get(0, counter_enc);                 //  считываем значение энкодера из EEPROM

  //инициализация состояний ножек управления дисплеем
  for (int i = 0; i < 4; i++) pinMode(anodPins[i], OUTPUT);
  for (int i = 0; i < 8; i++) pinMode(segmentsPins[i], OUTPUT);
  
    // настройка состояния светодиодов, по умолчанию СМ
    digitalWrite(LED_cmeters, HIGH);

    //настройка энкодера и UART порта
    Serial.begin(115200);
    attachInterrupt(0, isrA, CHANGE);
    attachInterrupt(1, isrB, CHANGE);

    p0 = digitalRead(ENC_A);
    p1 = digitalRead(ENC_B);

  // инициализация кнопок
   pinMode(buttonPin_F2, INPUT);
   pinMode(buttonPin_F1, INPUT);

   // инициализация пинов светодиодов
   pinMode(LED_cmeters, OUTPUT);

   // инициализация пинов датчика филамента
   pinMode(fil_det_out, OUTPUT);
}


//{A, B, C, D, E, F, G, DP}
int seg[12][8] = {
  {1, 1, 1, 1, 1, 1, 0, 0},     //Цифра 0
  {0, 1, 1, 0, 0, 0, 0, 0},     //Цифра 1
  {1, 1, 0, 1, 1, 0, 1, 0},     //Цифра 2
  {1, 1, 1, 1, 0, 0, 1, 0},     //Цифра 3
  {0, 1, 1, 0, 0, 1, 1, 0},     //Цифра 4
  {1, 0, 1, 1, 0, 1, 1, 0},     //Цифра 5
  {1, 0, 1, 1, 1, 1, 1, 0},     //Цифра 6
  {1, 1, 1, 0, 0, 0, 0, 0},     //Цифра 7
  {1, 1, 1, 1, 1, 1, 1, 0},     //Цифра 8
  {1, 1, 1, 1, 0, 1, 1, 0},     //Цифра 9
  {0, 0, 0, 0, 0, 0, 1, 0},     //Знак -
  {0, 0, 0, 0, 0, 0, 0, 0}      //Пустой разряд
};

int err[4][8] = {
  {0, 0, 0, 0, 0, 0, 0, 0},     //Пусто
  {1, 0, 0, 1, 1, 1, 1, 0},     //E
  {0, 0, 0, 0, 1, 0, 1, 0},     //r
  {0, 0, 0, 0, 1, 0, 1, 0}      //r
};

int End[4][8] = {
  {0, 0, 0, 0, 0, 0, 0, 0},     //Пусто
  {1, 0, 0, 1, 1, 1, 1, 0},     //E
  {0, 0, 1, 0, 1, 0, 1, 0},     //n
  {0, 1, 1, 1, 1, 0, 1, 0}      //d
};

static int arr[4][8];                               // Переменная-массив для хранения данных, которые не нужно каждый раз пересчитывать
float value = 0.0;
int counter = -1;

void loop() {
  
  encoder_pitch =  lengh_wheel / encoder_count;     // расчет шага энкодера на деление, ММ
  counter3 = counter_enc * encoder_pitch;           // перевод шагов энкодера в длину ММ
  counter3 = counter3 / counter4;                   // перевод значения длины из ММ в СМ
    if (counter_enc < 0, counter3 < 0)              // запрет отрицательного значения энкодера и длины
    {
//    counter_enc = counter_enc * -1;
    counter3 = counter3 * -1;
    }   
     
  EEPROM.put(0, counter_enc);         //запись значения счетчика в память для хранения
   
//вывод значения на дисплей
  counter += 1;
  if ((counter % 2) == 0) {           // Пауза между сменами 2 мс
    counter = 0;
    value = counter3;
    getDigits(value);
  }
  

    // вывод энкодера в UART порт
  if (flag) {
     flag = false;
     Serial.println("Length = ");
     Serial.println(counter3);
//     Serial.println("Filament_analog_detect  = ");
//     Serial.println(fil_det_analog);
     Serial.println("Filament_detect  = ");
     Serial.println(fil_det_digital);
     Serial.println("  ");     
    }
    
  // Настройка кнопоки сброса значения длины
 //   if (millis() - timing_but_F2 > 120){        // задержка срабатывания кнопки F2 и антидребезг
 //   timing_but_F2 = millis(); 
 //   buttonState_F2 = digitalRead(buttonPin_F2);
 //   if (buttonState_F2 == LOW) {
 //   // обнуление энкодера
 //   Serial.println(counter3);
 //   counter_enc = 0;
 //   counter3 = 0;
//  }
// }

  // Настройка кнопоки сброса значения длины
    
    if (millis() - timing_but_F2 > 120){        // задержка срабатывания кнопки F2 и антидребезг
    timing_but_F2 = millis(); 
    buttonState_F2 = digitalRead(buttonPin_F2);
    if (buttonState_F2 == LOW) {
    // обнуление энкодера
    Serial.println(counter3);
    counter_enc = 0;
    counter3 = 0;
  }
}

  // смена режима отображения длины филамента м, см, мм
    if (millis() - timing_but_F1 > 120){    // задержка срабатывания кнопки F1 и антидребезг
    timing_but_F1 = millis(); 
    buttonState_F1 = digitalRead(buttonPin_F1);
    if (buttonState_F1 == LOW) {
    ++counter2;
    
    if (counter2 == 1) //перевод СМ в М
    {
    counter4 = 1000;
    counter3 = counter3 / 100;            // перевод значения длины в СМ в М
     Serial.println(counter3);
     digitalWrite(LED_cmeters, LOW);
    }
  }
    
    if (counter2 == 2)   //перевод М в СМ
    {
      counter2 = 0;
      counter4 = 10;
      counter3 = counter3 * 100;            // перевод значения длины из М в СМ

     Serial.println(counter3);
     digitalWrite(LED_cmeters, HIGH);
     
     }
  }  

  
  fil_det_analog = analogRead(analogInPin);  //считывание значения датчика филамента
    if (fil_det_analog >= 512)
  {
   if (millis() - timing_analogIN > 2000){  // задержка вывода информации по UART и задержка срабатывания датчика
   digitalWrite(fil_det_out, LOW);         //установка состояния ножки детектора филамента
   fil_det_digital = 0;                    //установка значения выходного значения в UART о состоянии филамента
    timing_analogIN = millis(); 
//     Serial.println("Filament_analog_detect  = ");
//     Serial.println(fil_det_analog);
     Serial.println("Filament_detect  = ");
     Serial.println(fil_det_digital);
     Serial.println("  "); 
     }  

     displayMessage(End);
   }  

  else
    {
    digitalWrite(fil_det_out, HIGH);
    fil_det_digital = 1;
    displayMessage(arr);
    }

}


void getDigits (float value) {

  // Выдаем ошибку на те значения, которые не можем показать
//  if ((value >= 1000000) || (value <= -1)) {
  if ((value >= 1000000)) {
    for (int i = 0; i < 4; i++) {     // Каждый разряд по очереди
      for (int k = 0; k < 8; k++) {   // Каждый сегмент по очереди - исходя из заданной карты
        arr[i][k] = err[i][k];
      }
    }
    return; // Выходим
  }

  int digits = 4; // У нас 4 разряда
  if (value < 0) digits = 3; // Из-за минуса один символ убирается*/

  // Делим число на 2 группы - отдельно целую часть и дробную.
  int intPart = (int)abs(value);
  int intLength = ((String)intPart).length(); // Смотрим, сколько разрядов занимает целая часть

  char valueChars[8]; // По нормальному float в String преобразовать нельзя, поэтому...
  dtostrf(value, 5, 4, valueChars); //... копируем данные float в массив chars[]

  // На дробную часть у нас остается разрядов: digits-intLength
  String valueStr = valueChars;                                                 // Теперь с текстовым форматом можно работать
  //  Serial.print("valueStr: "); Serial.println(valueStr);

  int fracIndex = valueStr.indexOf(".");                                        // Получаем индекс начала дробной части
  String fracPartStr = valueStr.substring(fracIndex + 1, valueStr.length());    // Выделяем цифры дробной части
  int fracDigits = digits - intLength;
  fracPartStr = fracPartStr.substring(0, fracDigits);                           // Вычленяем цифры, которые будут выводиться на дисплей
  //  Serial.print("fracDigits: "); Serial.println(fracDigits);
  //  Serial.print("fracPartStr: "); Serial.println(fracPartStr);

  int fracInt = fracPartStr.toInt();                                            // Переменная для проверки, нужно ли что-то выводить, если нули, то нет
  //  Serial.print("fracInt: "); Serial.println(fracInt);

  // Собираем строку для отображения
  String output = (value < 0) ? "-" : "";
  output += (String)intPart;

  String outputFrac = ((digits - intLength <= 0) || (fracInt == 0)) ? "" : ((String)"." + fracPartStr);

  output += (String)outputFrac;

  // Дополняем символы спереди, если цифр слишком мало, например для "-1" делаем "  -1"
  String spaces = "     ";
  digits = 4;
  if (~output.indexOf(".")) digits += 1;
  if (output.length() < digits) output = spaces.substring(0, digits - output.length()) + output;

  // Формирум данные для показа:
  int dig = -1;
  for (int i = 0; i < output.length(); i++) {
    String _char = output.substring(i, i + 1);

    if (_char != ".") dig += 1; // Точка не занимает сегмент - увеличиваем на 1

    int actualdigit = 11; // По умолчанию пустой символ
    if ((_char == "-")) {
      actualdigit = 10;
    }
    else if (_char == " " || _char == ".") {
    }
    else {
      actualdigit = _char.toInt();
    }

    if (_char == ".") {
      arr[dig][7] = 1; // Если нужно - ставим точку
    }
    else  {
      for (int n = 0; n <= 7; n++) {
        arr[dig][n] = seg[actualdigit][n];
      }
    }
  }
}


//вывод значения длины на дисплей
void displayMessage(int dig[4][8]) {

//    if (millis() - timing_dislay < 1000){ // задержка вывода информации по UART
//    timing_dislay = millis(); 
  for (int i = 0; i < 4; i++) { // Каждый разряд по очереди
    for (int k = 0; k < 8; k++) {// Каждый сегмент по очереди - исходя из заданной карты
      digitalWrite(segmentsPins[k], ((dig[i][k] == 1) ? HIGH : LOW));
    }
    digitalWrite(anodPins[i], LOW);
   delay(1);
    digitalWrite(anodPins[i], HIGH);
        }
//    }
    
}
