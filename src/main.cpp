#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <qrcode.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <vector>

// --- Display Config ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// --- WiFi & Web Server ---
const char* ssid = "ESP32_QR_AP";
const char* password = "12345678";
AsyncWebServer server(80);

// --- QR Data ---
std::vector<String> qrLinks = {"https://youtube.com", "https://google.com"};
uint8_t qrcodeData[400];  // Static buffer (safe for long links)
int currentQRIndex = 0;

// --- Timing ---
unsigned long previousMillis = 0;
const long qrDisplayTime = 10000;   // 10 sec per QR
const long transitionTime = 1000;   // 1 sec message
bool showingTransition = false;
bool listUpdated = true;

// --- Draw the QR code ---
void drawQRCode(String text) {
  display.clearDisplay();
  QRCode qrcode;
  qrcode_initText(&qrcode, qrcodeData, 3, ECC_LOW, text.c_str());

  int scale = 2;
  int qrPixelSize = qrcode.size * scale;
  int offsetX = (SCREEN_WIDTH - qrPixelSize) / 2;
  int offsetY = (SCREEN_HEIGHT - qrPixelSize) / 2;

  for (uint8_t y = 0; y < qrcode.size; y++) {
    for (uint8_t x = 0; x < qrcode.size; x++) {
      if (qrcode_getModule(&qrcode, x, y)) {
        display.fillRect(offsetX + x * scale, offsetY + y * scale, scale, scale, SSD1306_WHITE);
      }
    }
  }
  display.display();
}

// --- Show transition message ---
void showTransition() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 25);
  display.println("Going to next QR...");
  display.display();
}

// --- Update QR display loop ---
void updateDisplay() {
  unsigned long currentMillis = millis();

  if (showingTransition) {
    if (currentMillis - previousMillis >= transitionTime) {
      showingTransition = false;
      previousMillis = currentMillis;
      currentQRIndex = (currentQRIndex + 1) % qrLinks.size();
      drawQRCode(qrLinks[currentQRIndex]);
    }
  } else {
    if (currentMillis - previousMillis >= qrDisplayTime) {
      showingTransition = true;
      previousMillis = currentMillis;
      showTransition();
    }
  }
}

void setup() {
  Serial.begin(115200);

  // --- Initialize OLED ---
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED failed");
    for (;;);
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Starting WiFi AP...");
  display.display();

  // --- Start Wi-Fi Access Point ---
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(ssid, password)) {
    Serial.println("⚠️ Failed to start AP!");
  } else {
    Serial.println("✅ WiFi AP Started!");
    Serial.print("SSID: "); Serial.println(ssid);
    Serial.print("Password: "); Serial.println(password);
    Serial.print("IP Address: "); Serial.println(WiFi.softAPIP());
  }

  display.setCursor(0, 15);
  display.println("WiFi Ready!");
  display.println("SSID: ESP32_QR_AP");
  display.println("Pass: 12345678");
  display.display();
  delay(2000);

  // --- Web Page: Add/Remove Links ---
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    String html = "<html><body><h2>ESP32 QR Link Manager</h2>";

    html += "<form action=\"/add\" method=\"GET\">"
            "Add Link: <input name=\"url\" style='width:250px;'>"
            "<input type=\"submit\" value=\"Add\"></form>";

    html += "<form action=\"/remove\" method=\"GET\">"
            "Remove Link Index: <input name=\"index\" type=\"number\" min=\"0\" max=\"" + String(qrLinks.size()-1) + "\">"
            "<input type=\"submit\" value=\"Remove\"></form>";

    html += "<h3>Current Links:</h3><ul>";
    for (size_t i = 0; i < qrLinks.size(); i++) {
      html += "<li>[" + String(i) + "] " + qrLinks[i] + "</li>";
    }
    html += "</ul></body></html>";

    request->send(200, "text/html", html);
  });

  // --- Add Link Handler ---
  server.on("/add", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("url")) {
      String newLink = request->getParam("url")->value();
      if (newLink.length() > 0) {
        qrLinks.push_back(newLink);
        currentQRIndex = 0;
        listUpdated = true;
        request->send(200, "text/html", "<p>✅ Link added!</p><a href='/'>Back</a>");
        Serial.println("Link added: " + newLink);
        return;
      }
    }
    request->send(200, "text/html", "<p>⚠️ No link entered!</p><a href='/'>Back</a>");
  });

  // --- Remove Link Handler ---
  server.on("/remove", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("index")) {
      int index = request->getParam("index")->value().toInt();
      if (index >= 0 && index < qrLinks.size()) {
        String removed = qrLinks[index];
        qrLinks.erase(qrLinks.begin() + index);
        listUpdated = true;
        currentQRIndex = 0;
        request->send(200, "text/html", "<p>🗑️ Removed: " + removed + "</p><a href='/'>Back</a>");
        Serial.println("Removed: " + removed);
        return;
      }
    }
    request->send(200, "text/html", "<p>⚠️ Invalid index!</p><a href='/'>Back</a>");
  });

  // --- Start Web Server ---
  server.begin();
  Serial.println("Web server started!");

  drawQRCode(qrLinks[currentQRIndex]);
  previousMillis = millis();
}

void loop() {
  if (qrLinks.empty()) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(10, 25);
    display.println("No Links Added!");
    display.display();
    delay(500);
  } else {
    updateDisplay();
  }
}
