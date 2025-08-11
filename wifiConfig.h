#include <EEPROM.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WebServer.h>
WebServer webServer(80);
#include <Ticker.h>
Ticker blinker;

String ssid;
String password;
#define ledPin 2
#define btnPin 0
unsigned long lastTimePress=millis();
#define PUSHTIME 5000
int wifiMode; //0:Chế độ cấu hình, 1:Chế độ kết nối, 2: Mất wifi
unsigned long blinkTime=millis();

// Thêm biến để theo dõi thời gian kết nối WiFi
unsigned long wifiConnectTime = 0;
#define WIFI_TIMEOUT 30000  // 30 giây timeout

const char html[] PROGMEM = R"html( 
  <!DOCTYPE html>
    <html>
    <head>
        <meta charset="utf-8">
        <meta name="viewport" content="width=device-width, initial-scale=1">
        <title>SETTING WIFI INFORMATION</title>
        <style type="text/css">
          body{display: flex;justify-content: center;align-items: center;}
          button{width: 135px;height: 40px;margin-top: 10px;border-radius: 5px}
          label, span{font-size: 25px;}
          input{margin-bottom: 10px;width:275px;height: 30px;font-size: 17px;}
          select{margin-bottom: 10px;width: 280px;height: 30px;font-size: 17px;}
        </style>
    </head>
    <body>
      <div>
        <h3 style="text-align: center;">SETTING WIFI INFORMATION</h3>
        <p id="info" style="text-align: center;">Scanning wifi network...!</p>
        <label>Wifi name:</label><br>
        <select id="ssid">
          <option>Choose wifi name!</option>
        </select><br>
        <label>Password:</label><br>
        <input id="password" type="text"><br>

        <button onclick="saveWifi()" style="background-color: cyan;margin-right: 10px">SAVE</button>
        <button onclick="reStart()" style="background-color: pink;">RESTART</button>
      </div>
        <script type="text/javascript">
          window.onload=function(){
            scanWifi();
          }
          var xhttp = new XMLHttpRequest();
          function scanWifi(){
            xhttp.onreadystatechange = function(){
              if(xhttp.readyState==4&&xhttp.status==200){
                data = xhttp.responseText;
                document.getElementById("info").innerHTML = "WiFi scan completed!"
                var obj = JSON.parse(data);
                    var select = document.getElementById("ssid");
                    for(var i=0; i<obj.length;++i){
                      select[select.length] = new Option(obj[i],obj[i]);
                    }
              }
            }
            xhttp.open("GET","/scanWifi",true);
            xhttp.send();
          }
          function saveWifi(){
            ssid = document.getElementById("ssid").value;
            pass = document.getElementById("password").value;
            xhttp.onreadystatechange = function(){
              if(xhttp.readyState==4&&xhttp.status==200){
                data = xhttp.responseText;
                alert(data);
              }
            }
            xhttp.open("GET","/saveWifi?ssid="+ssid+"&pass="+pass,true);
            xhttp.send();
          }
          function reStart(){
            xhttp.onreadystatechange = function(){
              if(xhttp.readyState==4&&xhttp.status==200){
                data = xhttp.responseText;
                alert(data);
              }
            }
            xhttp.open("GET","/reStart",true);
            xhttp.send();
          }
        </script>
    </body>
  </html>
)html";

void blinkLed(uint32_t t){
  if(millis()-blinkTime>t){
    digitalWrite(ledPin,!digitalRead(ledPin));
    blinkTime=millis();
  }
}

void ledControl(){
  if(digitalRead(btnPin)==LOW){
    if(millis()-lastTimePress<PUSHTIME){
      blinkLed(1000);
    }else{
      blinkLed(50);
    }
  }else{
    if(wifiMode==0){
      blinkLed(50);
    }else if(wifiMode==1){
      blinkLed(3000);
    }else if(wifiMode==2){
      blinkLed(300);
    }
  }
}

// Forward declarations (khai báo trước)
void setupAPMode();
void setupWebServer();

void WiFiEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:  // Sử dụng event name mới
      Serial.println("Connected to WiFi");
      Serial.print("IP Address: ");
      Serial.println(WiFi.localIP());
      wifiMode=1;
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: // Sử dụng event name mới
      Serial.println("Disconnected from WiFi");
      wifiMode=2;
      // Thêm delay trước khi reconnect
      delay(1000);
      WiFi.begin(ssid, password);
      wifiConnectTime = millis(); // Reset timer
      break;
    default:
      break;
  }
}

void setupAPMode(){
  Serial.println("ESP32 wifi network created!");
  WiFi.mode(WIFI_AP);
  WiFi.disconnect(); // Ngắt kết nối STA mode
  delay(100);
  
  uint8_t macAddr[6];
  WiFi.softAPmacAddress(macAddr);
  String ssid_ap="ESP32-"+String(macAddr[4],HEX)+String(macAddr[5],HEX);
  ssid_ap.toUpperCase();
  
  bool apResult = WiFi.softAP(ssid_ap.c_str());
  if(apResult) {
    Serial.println("Access point name: " + ssid_ap);
    Serial.println("Web server access address: " + WiFi.softAPIP().toString());
    wifiMode = 0;
    setupWebServer(); // Setup web server khi ở AP mode
  } else {
    Serial.println("Failed to create access point!");
  }
}

void setupWebServer(){
  webServer.on("/",[]{
    webServer.send(200, "text/html", html);
  });
  
  webServer.on("/scanWifi",[]{
    Serial.println("Scanning wifi network...!");
    WiFi.scanDelete(); // Xóa kết quả scan cũ
    int wifi_nets = WiFi.scanNetworks(false, true); // Scan đồng bộ
    
    DynamicJsonDocument doc(1024); // Tăng kích thước buffer
    if(wifi_nets > 0) {
      for(int i=0; i<wifi_nets; ++i){
        String ssidName = WiFi.SSID(i);
        if(ssidName.length() > 0) { // Chỉ thêm SSID không rỗng
          Serial.println("Found: " + ssidName);
          doc.add(ssidName);
        }
      }
    }
    
    String wifiList = "";
    serializeJson(doc, wifiList);
    Serial.println("Wifi list: " + wifiList);
    webServer.send(200,"application/json",wifiList);
  });
  
  webServer.on("/saveWifi",[]{
    String ssid_temp = webServer.arg("ssid");
    String password_temp = webServer.arg("pass");
    
    // Kiểm tra dữ liệu đầu vào
    if(ssid_temp.length() == 0 || ssid_temp == "Choise wifi name!") {
      webServer.send(400,"text/plain","Please select a valid WiFi network!");
      return;
    }
    
    Serial.println("SSID: " + ssid_temp);
    Serial.println("PASS: " + password_temp);
    
    // Xóa dữ liệu cũ trước khi ghi mới
    for(int i = 0; i < 96; i++) {
      EEPROM.write(i, 0);
    }
    
    EEPROM.writeString(0, ssid_temp);
    EEPROM.writeString(32, password_temp);
    bool commitResult = EEPROM.commit();
    
    if(commitResult) {
      webServer.send(200,"text/plain","Wifi has been saved! ESP32 will restart in 3 seconds...");
    } else {
      webServer.send(500,"text/plain","Failed to save WiFi settings!");
    }
  });
  
  webServer.on("/reStart",[]{
    webServer.send(200,"text/plain","ESP32 is restarting!");
    delay(1000);
    ESP.restart();
  });
  
  webServer.begin();
  Serial.println("Web server started");
}

void setupWifi(){
  if(ssid!="" && ssid.length() > 0){
    Serial.println("Connecting to wifi: " + ssid);
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(); // Ngắt kết nối cũ trước khi kết nối mới
    delay(100);
    
    // Thử kết nối với timeout
    WiFi.begin(ssid, password);
    WiFi.onEvent(WiFiEvent);
    wifiConnectTime = millis();
    
    // Chờ kết nối với timeout
    while (WiFi.status() != WL_CONNECTED && millis() - wifiConnectTime < WIFI_TIMEOUT) {
      delay(500);
      Serial.print(".");
    }
    
    if(WiFi.status() != WL_CONNECTED) {
      Serial.println("\nWiFi connection failed! Switching to AP mode...");
      setupAPMode();
    }
  }else{
    setupAPMode();
  }
}

void checkButton(){
  if(digitalRead(btnPin)==LOW){
    Serial.println("Press and hold for 5 seconds to reset to default!");
    if(millis()-lastTimePress>PUSHTIME){
      // Xóa EEPROM
      for(int i=0; i<100;i++){
        EEPROM.write(i,0);
      }
      bool commitResult = EEPROM.commit();
      if(commitResult) {
        Serial.println("EEPROM memory erased!");
      } else {
        Serial.println("Failed to erase EEPROM!");
      }
      delay(2000);
      ESP.restart();
    }
    delay(1000);
  }else{
    lastTimePress=millis();
  }
}

// Thêm hàm kiểm tra kết nối WiFi định kỳ
void checkWiFiConnection() {
  if(wifiMode == 1 && WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi connection lost, attempting to reconnect...");
    wifiMode = 2;
    WiFi.begin(ssid, password);
    wifiConnectTime = millis();
  }
  
  // Nếu đang trong trạng thái kết nối và quá timeout
  if(wifiMode == 2 && millis() - wifiConnectTime > WIFI_TIMEOUT) {
    Serial.println("WiFi reconnection timeout, switching to AP mode...");
    setupAPMode();
  }
}

class Config{
public:
  void begin(){
    Serial.begin(115200);
    Serial.println("Starting ESP32 WiFi Config...");
    
    pinMode(ledPin,OUTPUT);
    pinMode(btnPin,INPUT_PULLUP);
    blinker.attach_ms(50, ledControl);
    
    // Khởi tạo EEPROM
    if(!EEPROM.begin(100)) {
      Serial.println("Failed to initialize EEPROM");
      return;
    }
    
    // Đọc WiFi credentials từ EEPROM
    ssid = EEPROM.readString(0);
    password = EEPROM.readString(32);
    
    // Xóa ký tự null và whitespace
    ssid.trim();
    password.trim();
    
    if(ssid.length() > 0){
      Serial.println("Saved WiFi - Name: " + ssid);
      Serial.println("Saved WiFi - Pass length: " + String(password.length()));
    } else {
      Serial.println("No saved WiFi credentials found");
    }
    
    setupWifi();
  }
  
  void run(){
    checkButton();
    checkWiFiConnection(); // Thêm kiểm tra kết nối WiFi
    if(wifiMode == 0) {
      webServer.handleClient();
    }
  }
} wifiConfig;