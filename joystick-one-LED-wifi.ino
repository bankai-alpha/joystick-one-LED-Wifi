// ESP32 Universal ESP-NOW Code - Fixed Memory Issues
// Same code for both devices - auto-detects sender/receiver
// Joystick on pin D35, LED on pin D25

#include <esp_now.h>
#include <WiFi.h>

// MAC ADDRESSES - UPDATE THESE WITH YOUR ACTUAL MAC ADDRESSES
uint8_t senderMAC[] =   {0x24, 0xDC, 0xC3, 0x9B, 0xEE, 0x34};  // Replace with joystick ESP32 MAC
uint8_t receiverMAC[] = {0x14, 0x2B, 0x2F, 0xC5, 0x73, 0xAC};  // Replace with LED ESP32 MAC

//uint8_t receiverMAC[] =   {0x14, 0x2B, 0x2F, 0xC5, 0x73, 0xAC};  // ESP32 with joystick
//uint8_t  senderMAC[] = {0x14, 0xDC, 0xC3, 0x9B, 0x64, 0x20};  // ESP32 with LED

// Pin definitions
const int JOYSTICK_PIN = 35;  // Analog pin for joystick
const int LED_PIN = 25;       // PWM pin for LED

// PWM settings
const int PWM_FREQUENCY = 5000;  // 5 KHz
const int PWM_RESOLUTION = 8;    // 8-bit resolution (0-255)

// Device role detection
bool isSender = false;
bool isReceiver = false;

// Structure for data transmission
typedef struct struct_message {
  int brightness;
  bool isConnected;
} struct_message;

struct_message myData;
unsigned long lastReceiveTime = 0;
const unsigned long TIMEOUT_MS = 1000;

// Current device MAC as string for comparison
String deviceMAC;

// Callback when data is sent (sender only)
void OnDataSent(const esp_now_send_info_t *info, esp_now_send_status_t status) {
  Serial.print("Send Status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}

// Callback when data is received (receiver only)
void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len) {
  memcpy(&myData, incomingData, sizeof(myData));
  lastReceiveTime = millis();
  
  // Set LED brightness
  ledcWrite(LED_PIN, myData.brightness);
  
  Serial.print("Received Brightness: ");
  Serial.print(myData.brightness);
  Serial.println(" -> LED Updated!");
}

void detectDeviceRole() {
  // Get this device's MAC address
  deviceMAC = WiFi.macAddress();
  
  // Simple string comparison for MAC addresses
  String senderMACStr = "";
  String receiverMACStr = "";
  
  // Convert MAC arrays to strings for comparison
  for(int i = 0; i < 6; i++) {
    if(i > 0) {
      senderMACStr += ":";
      receiverMACStr += ":";
    }
    if(senderMAC[i] < 16) {
      senderMACStr += "0";
    }
    senderMACStr += String(senderMAC[i], HEX);
    senderMACStr.toUpperCase();
    
    if(receiverMAC[i] < 16) {
      receiverMACStr += "0";
    }
    receiverMACStr += String(receiverMAC[i], HEX);
    receiverMACStr.toUpperCase();
  }
  
  Serial.print("Device MAC: ");
  Serial.println(deviceMAC);
  Serial.print("Looking for Sender: ");
  Serial.println(senderMACStr);
  Serial.print("Looking for Receiver: ");
  Serial.println(receiverMACStr);
  
  if(deviceMAC == senderMACStr) {
    isSender = true;
    Serial.println("🕹️  DEVICE ROLE: SENDER (Joystick Controller)");
  } else if(deviceMAC == receiverMACStr) {
    isReceiver = true;
    Serial.println("💡 DEVICE ROLE: RECEIVER (LED Controller)");
  } else {
    // Auto-detect based on hardware test
    Serial.println("🔍 MAC not in list - Auto-detecting role...");
    
    // Simple joystick test - check if pin gives reasonable analog readings
    pinMode(JOYSTICK_PIN, INPUT);
    delay(100);
    int testReading1 = analogRead(JOYSTICK_PIN);
    delay(50);
    int testReading2 = analogRead(JOYSTICK_PIN);
    
    Serial.print("Joystick test readings: ");
    Serial.print(testReading1);
    Serial.print(", ");
    Serial.println(testReading2);
    
    // If readings are in reasonable range, assume it's connected to joystick
    if(testReading1 > 50 && testReading1 < 4000) {
      isSender = true;
      Serial.println("🕹️  AUTO-DETECTED: SENDER (Joystick detected)");
    } else {
      isReceiver = true;
      Serial.println("💡 AUTO-DETECTED: RECEIVER (No joystick, using as LED controller)");
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(3000);  // Longer delay for stability
  
  Serial.println("=== ESP32 ESP-NOW UNIVERSAL CODE ===");
  
  // Set device as WiFi Station
  WiFi.mode(WIFI_STA);
  delay(1000);
  
  // Detect device role first
  detectDeviceRole();
  
  // Initialize ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("❌ Error initializing ESP-NOW");
    return;
  }
  
  if(isSender) {
    // SENDER SETUP
    Serial.println("⚙️  Setting up as SENDER...");
    
    esp_now_register_send_cb(OnDataSent);
    
    // Add receiver as peer
    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, receiverMAC, 6);
    peerInfo.channel = 0;
    peerInfo.encrypt = false;
    
    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
      Serial.println("❌ Failed to add receiver peer");
      return;
    }
    
    pinMode(JOYSTICK_PIN, INPUT);
    Serial.println("🚀 Sender ready! Move joystick to send data.");
    
  } else if(isReceiver) {
    // RECEIVER SETUP
    Serial.println("⚙️  Setting up as RECEIVER...");
    
    esp_now_register_recv_cb(OnDataRecv);
    
    // Configure LED
    ledcAttach(LED_PIN, PWM_FREQUENCY, PWM_RESOLUTION);
    ledcWrite(LED_PIN, 0);  // Start with LED off
    
    Serial.println("🚀 Receiver ready! Waiting for joystick data...");
  }
  
  Serial.println("✅ Setup complete!");
}

void loop() {
  if(isSender) {
    // SENDER LOOP - Read joystick and send data
    int joystickValue = analogRead(JOYSTICK_PIN);
    int brightness = map(joystickValue, 0, 4095, 0, 255);
    
    myData.brightness = brightness;
    myData.isConnected = true;
    
    // Send data
    esp_err_t result = esp_now_send(receiverMAC, (uint8_t *) &myData, sizeof(myData));
    
    Serial.print("Joystick: ");
    Serial.print(joystickValue);
    Serial.print(" -> Brightness: ");
    Serial.print(brightness);
    Serial.println(result == ESP_OK ? " ✓" : " ✗");
    
    delay(100);  // Slightly longer delay to reduce traffic
    
  } else if(isReceiver) {
    // RECEIVER LOOP - Check for connection timeout
    if (millis() - lastReceiveTime > TIMEOUT_MS && lastReceiveTime != 0) {
      ledcWrite(LED_PIN, 0);  // Turn off LED if connection lost
      Serial.println("⚠️  Connection lost - LED turned off");
      lastReceiveTime = 0;
    }
    delay(100);
  }
}
