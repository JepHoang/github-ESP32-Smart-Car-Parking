# ESP32 Smart Car Parking System

## 📝 Overview
This project is an automated smart parking control and monitoring system built on the ESP32 microcontroller[cite: 1]. It provides a comprehensive solution for managing vehicle entry/exit, monitoring available parking slots in real-time, calculating parking fees, and ensuring environmental safety[cite: 1]. 

<img width="600" height="300" alt="image" src="https://github.com/user-attachments/assets/4db65a16-f8bb-44aa-8a11-85845f16a32e" />

## ✨ Key Features
* **Automated Access Control:** Uses RFID (RC522) to authenticate vehicles and automatically controls the entrance/exit barriers using SG90 Servo motors[cite: 1].
* **Real-time Slot Monitoring:** Utilizes active infrared (IR) sensors combined with PCF8574 I2C expanders to track up to 8 parking slots continuously[cite: 1].
* **Safety & Fire Alarm System:** Integrates MQ-2 (gas/smoke) and KY-026 (flame) sensors[cite: 1]. Upon detecting danger, the system triggers a buzzer, flashes warning LEDs, and automatically opens all gates for emergency evacuation[cite: 1].
* **Local Web Dashboard:** Hosts an asynchronous web server on the ESP32, providing a real-time dashboard via WebSockets to monitor slot status, vehicle sessions, and alarms without needing a third-party app[cite: 1].
* **Cloud Data Logging & Fee Calculation:** Employs FreeRTOS tasks to log parking history (entry and exit times, UID) and automatically calculated fees directly to Google Sheets via HTTPS[cite: 1].
* **Local Display:** Displays system status, available slots, and interactive messages on a 1602 LCD screen via I2C[cite: 1].

## 🛠️ Hardware Components
  <img width="300" height="300" alt="image" src="https://github.com/user-attachments/assets/c969d969-dda4-4830-a5b6-6a4468598acf" />
  
  <img width="300" height="300" alt="image" src="https://github.com/user-attachments/assets/82c4f4d3-65ca-4ea5-97ed-c0b49b9b98b8" />
  
* **Microcontroller:** ESP32 WROOM 32D Dev Kit[cite: 1]
* **Sensors:** 
  * IR Obstacle Sensors (for slot and gate monitoring)[cite: 1]
  * MQ-2 Gas/Smoke Sensor[cite: 1]
  * KY-026 Flame Sensor[cite: 1]
* **Modules & Actuators:**
  * MFRC522 RFID Module (SPI interface)[cite: 1]
  * SG90 Micro Servo Motors[cite: 1]
  * PCF8574T 8-bit I/O Expander (I2C interface)[cite: 1]
  * LCD 1602 with I2C adapter[cite: 1]
  
## 💻 Software & Technologies

<img width="500" height="700" alt="image" src="https://github.com/user-attachments/assets/d2803d9c-275b-40ea-9043-0d1c6ce0b24e" />

* **Language:** C/C++[cite: 1]
* **RTOS:** FreeRTOS (used for non-blocking Google Sheets synchronization)[cite: 1]
* **Web Technologies:** HTML, CSS, JavaScript (WebSocket) for the local dashboard[cite: 1]
  
* **Storage:** ESP32 NVS (Non-Volatile Storage) to prevent data loss of active parking sessions during power outages[cite: 1].

## 🚀 How to Run (Quick Start)

<img width="300" height="500" alt="image" src="https://github.com/user-attachments/assets/a26b1ecb-0e3c-46bd-b2ab-74e709a8a358" />

1. **Hardware Setup:** Connect the components according to the schematic[cite: 1]. Ensure the system is powered by a stable 5V DC source (via HLK-PM01 or external jack)[cite: 1].
2. **Network Configuration:** The ESP32 will attempt to connect to the predefined Wi-Fi network[cite: 1]. If it fails, it will automatically switch to Access Point (AP) mode with the SSID `BaiDoXe_AP`[cite: 1].
3. **Web Dashboard:** Access the dashboard by entering the ESP32's IP address into a web browser on a device connected to the same network[cite: 1].
   
<img width="400" height="400" alt="image" src="https://github.com/user-attachments/assets/a226d226-af42-4c31-8daa-54b169a04823" />

<img width="400" height="300" alt="image" src="https://github.com/user-attachments/assets/3073dc76-388e-4fcc-b86f-a9caea1fa79d" />



