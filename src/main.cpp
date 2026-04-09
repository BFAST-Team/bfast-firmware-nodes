#include <Arduino.h>
#include <WiFi.h>

#include <Layer1_LoRa.h>
#include <LoRaLayer2.h>
#include <SSD1306Wire.h>
#include <AsyncTCP.h>

#define PIN_LORA_CS 18
#define PIN_LORA_RESET 23
#define PIN_LORA_DIO 26

#define PIN_OLED_SDA 21
#define PIN_OLED_SCL 22

#define LORA_FREQUENCY 433

char nodeAddress[9]; // 8 chars + null terminator

SSD1306Wire display(0x3c, PIN_OLED_SDA, PIN_OLED_SCL);

Layer1Class *layer1;
LL2Class *layer2;

AsyncServer tcpServer(241);

struct FloodData
{
    float waterLevel;
    uint32_t rain;
};

volatile float currentWaterLevel;
volatile uint32_t currentRain;

void setupLoRa()
{
    layer1 = new Layer1Class();
    layer1->setPins(PIN_LORA_CS, PIN_LORA_RESET, PIN_LORA_DIO);
    layer1->setLoRaFrequency(LORA_FREQUENCY * 1E6);
    // layer1->setTxPower(30);
    if (layer1->init())
    {
        layer2 = new LL2Class(layer1);
        layer2->setLocalAddress(nodeAddress);
        layer2->init();
    }
}

void setupDisplay()
{
    display.init();
    display.flipScreenVertically();
    display.clear();
    display.display();
}

void showSplash()
{
    char bootLogoBuffer[32];
    display.setFont(ArialMT_Plain_24);
    const char *name = "BFAST";
    display.drawString(0, 0, name);
    int nameEnd = display.getStringWidth(name);
    display.setFont(ArialMT_Plain_10);
    display.drawString(nameEnd + 4, 0, "Node");
    display.setFont(ArialMT_Plain_16);
    display.drawStringf(0, 28, bootLogoBuffer, "%s", nodeAddress);
    display.display();
    delay(3000);
    display.clear();
    display.display();
}

void setupWiFi()
{
    char ssid[64];
    sprintf(ssid, "bfast-node %s", nodeAddress);

    WiFi.softAP(ssid);
}

void setupTcp()
{
    tcpServer.onClient(
        [](void *arg, AsyncClient *client)
        {
            client->onData(
                [](void *arg, AsyncClient *client, void *data, size_t length)
                {
                    struct FloodData *floodData = (FloodData *)data;
                    currentWaterLevel = floodData->waterLevel;
                    currentRain = floodData->rain;
                });
        },
        nullptr);

    tcpServer.begin();
}

void setup()
{
    uint8_t mac[6];
    WiFi.macAddress(mac);

    sprintf(nodeAddress, "%02x%02x%02x%02x", mac[2], mac[3], mac[4], mac[5]);
    // sprintf(mac, "%02x%02x%02x%02x", 0xf1, 0x00, 0x0d, 0xed);

    Serial.begin(115200);
    Serial.printf("MAC: %02x%02x%02x%02x%02x%02x\n", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    Serial.printf("ID: %s\n", nodeAddress);

    setupDisplay();
    showSplash();
    setupLoRa();
    setupWiFi();
    setupTcp();
}

int current = 0;

void loop()
{
    layer2->daemon();

    struct Datagram data = {};
    memcpy(data.destination, BROADCAST, 4);
    // memset(data.message, 0, MESSAGE_LENGTH);

    data.type = 0xf1;

    struct FloodData floodData;
    floodData.waterLevel = currentWaterLevel;
    floodData.rain = currentRain;
    memcpy(data.message, &floodData, sizeof(FloodData));

    struct FloodData *test = (FloodData *)&data.message;
    Serial.printf("Level: %.2f, Rain: %d\n", test->waterLevel, test->rain);

    layer2->writeData(data, DATAGRAM_HEADER + sizeof(FloodData));

    uint32_t d = 1000 + random(1000, 3000);
    Serial.printf("Delay: %d\n", d);
    delay(d);
}