#include <Preferences.h>
#include <Arduino.h>
#include "www.h"
#define IR_RECEIVE_PIN  15
#define IR_SEND_PIN     4 
#define IR_SLOTS 10
#define MAX_IR_NAME_SIZE 20

// #define TONE_PIN 4
// #define APPLICATION_PIN 5
// #define ALTERNATIVE_IR_FEEDBACK_LED_PIN 6  // E.g. used for examples which use LED_BUILDIN for example output.
// #define _IR_TIMING_TEST_PIN 7

#define SEND_PWM_BY_TIMER  

// #if !defined(FLASHEND)
// #define FLASHEND 0xFFFF
// #endif

// #if !defined(STR_HELPER)
// #define STR_HELPER(x) #x
// #define STR(x) STR_HELPER(x)
// #endif

#include <IRremote.hpp>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>


#define RAW_BUFFER_LENGTH  750 // we require 2 buffer of this size for this example

    // #define EXCLUDE_EXOTIC_PROTOCOLS // saves around 650 bytes program memory if all other protocols are active
    //#define RECORD_GAP_MICROS 12000   // Default is 8000. Activate it for some LG air conditioner protocols

//#define DEBUG // Activate this for lots of lovely debug output from the decoders.

Preferences prf;
AsyncWebServer server(80);

#define MAX_SSID_LEN 20
#define MAX_SSIDPASS_LEN 30

char ssid[MAX_SSID_LEN + 1];
char ssidPass[MAX_SSIDPASS_LEN + 1];

// Storage for the recorded code
struct storedIRDataStruct {
    char nickname[MAX_IR_NAME_SIZE];
    IRData receivedIRData;
    // extensions for sendRaw
    uint8_t rawCode[RAW_BUFFER_LENGTH]; // The durations if raw
    uint8_t rawCodeLength; // The length of the code
} sCapturedIRData;
//storedIRDataStruct irSlots[IR_SLOTS + 1];

short irArmed = false;
char irName[MAX_IR_NAME_SIZE];
ulong armTime = 0;
#define ARM_TIMEOUT 5000

bool sSendButtonWasActive;

void armIRReceiver(uint8_t pos);
bool storeCode();
void setupRoutes();
void initWiFi();
void clearIRSlot(int pos);
void sendCode(storedIRDataStruct *aIRDataToSend);
void sendCodeFromFlash(uint8_t pos);
void saveIRToFlash(storedIRDataStruct irds, int pos);
bool getIRFromFlash(storedIRDataStruct* irds, int pos);
bool getNetworkAuthFromFlash(char *ssidOut, char *passOut);
String generateClientResponse(const char* message = "", bool includeIrSlots = true);
void setNetwork(const char* network, const char* pass, bool saveOnSuccess = false, bool abortIfPreviouslyHung = false);

void setup() {

    pinMode(2,OUTPUT);

    Serial.begin(115200);
    // delay(4000); //Wait for serial to be ready if attached
    Serial.println(F("START " __FILE__ " from " __DATE__ "\r\nUsing library version " VERSION_IRREMOTE));

    initIR();
    initWiFi();
 
    setupRoutes();

    server.begin();

}

void loop() {
    if (irArmed && (millis() > (armTime + ARM_TIMEOUT))){
        irArmed = 0;
        IrReceiver.stop();
        Serial.println("Timed out waiting for IR code");
    } else if (irArmed && IrReceiver.decode()) {
        if (storeCode()){
            irArmed = 0;
            IrReceiver.stop();
        } else {
            IrReceiver.resume(); 
        }
    }
    delay(1);
}

void setupRoutes(){
 
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
        Serial.println("Received index request");
        request->send(200, "text/html", index_html);
    });

    server.on("/showip", HTTP_GET, [](AsyncWebServerRequest *request){
        Serial.println("Received index request");
        char buff[100];
        snprintf(buff, 100, "Hotspot IP: %s<br/>Local IP: %s", WiFi.softAPIP().toString().c_str(), WiFi.localIP().toString().c_str());
        request->send(200, "text/html", generateClientResponse(buff, false));
    });
 
    server.on("/killAP", HTTP_GET, [](AsyncWebServerRequest *request){
        WiFi.softAPdisconnect(true);
        Serial.println("Killed access point");
        request->send(200, "text/html", generateClientResponse("Killed access point"));
    });

    server.on("/irList", HTTP_GET, [](AsyncWebServerRequest *request){
        Serial.println("Received IR list GET request");
        request->send(200, "text/plain", generateClientResponse("Reloaded IR list"));
    });

    server.on("/irList", HTTP_POST, [](AsyncWebServerRequest *request){
        Serial.println("Received IR list POST request");
        request->send(200, "text/plain", generateClientResponse("Reloaded IR list"));
    });

    server.on("/clear", HTTP_GET, [](AsyncWebServerRequest *request){

        Serial.println("Clear request params received:");
        int args = request->args();
        for(int i=0;i<args;i++){
            Serial.printf("ARG[%s]: %s\n", request->argName(i).c_str(), request->arg(i).c_str());
        }

        const AsyncWebParameter* pSlot = request->getParam("s", false, false);
        if (!pSlot){
            Serial.println("Invalid slot provided for clear code request");
            request->send(200, "text/plain", generateClientResponse());
            return;
        }
        Serial.printf("Received slot param for clear: %s(%p)\n", pSlot->value(), pSlot);

        uint8_t iSlot = strtol(pSlot->value().c_str(), NULL, 10);
        Serial.printf("Parsed slot: %d\n", iSlot);
        
        clearIRSlot(iSlot);


        char message[20];
        snprintf(message, 20, "Cleared slot: %d", iSlot);
        request->send(200, "text/plain", generateClientResponse(message));
    });

    server.on("/send", HTTP_GET, [](AsyncWebServerRequest *request){


        Serial.println("Send request params received:");
        int args = request->args();
        for(int i=0;i<args;i++){
            Serial.printf("ARG[%s]: %s\n", request->argName(i).c_str(), request->arg(i).c_str());
        }

        const AsyncWebParameter* pSlot = request->getParam("s", false, false);
         if (!pSlot){
            Serial.println("Invalid slot provided for send code request");
            request->send(200, "text/plain", generateClientResponse());
            return;
         }
        Serial.printf("Received slot param for send: %s(%p)\n", pSlot->value(), pSlot);

        uint8_t iSlot = strtol(pSlot->value().c_str(), NULL, 10);
        Serial.printf("Parsed slot: %d\n", iSlot);

        Serial.printf("parsed int from set val: %d\n", iSlot);

        sendCodeFromFlash(iSlot);

        request->send(200, "text/plain", generateClientResponse());
    });

    server.on("/setNet", HTTP_GET, [](AsyncWebServerRequest *request){
        
        Serial.println("setNet request params received:");
        int args = request->args();
        for(int i=0;i<args;i++){
            Serial.printf("ARG[%s]: %s\n", request->argName(i).c_str(), request->arg(i).c_str());
        }

        if(!request->hasParam("ssid", false, false)
            || !request->hasParam("pass", false, false)) {
            Serial.println("Received setNet request without valid ssid and pass");
            request->send(200, "text/plain", generateClientResponse());
            return;
        }
        

        const AsyncWebParameter* pSsid = request->getParam("ssid", false, false);
        const AsyncWebParameter* pPass = request->getParam("pass", false, false);

        request->send(200, "text/plain", generateClientResponse("Switching networks now...", false));
        setNetwork(pSsid->value().c_str(), pPass->value().c_str(), true);

    });

    server.on("/manSetIR", HTTP_GET, [](AsyncWebServerRequest *request){
        
        Serial.println("manSetIR params received:");
        int args = request->args();
        for(int i=0;i<args;i++){
            Serial.printf("ARG[%s]: %s\n", request->argName(i).c_str(), request->arg(i).c_str());
        }
        

        const AsyncWebParameter* pName = request->getParam("name", false, false);
        const AsyncWebParameter* pSlot = request->getParam("slot", false, false);
        const AsyncWebParameter* pProtocol = request->getParam("p", false, false);
        const AsyncWebParameter* pAddress = request->getParam("a", false, false);
        const AsyncWebParameter* pCommand = request->getParam("c", false, false);
        const AsyncWebParameter* pFlags = request->getParam("f", false, false);

        if (!pName || !pSlot || !pProtocol || !pAddress || !pCommand || !pFlags){
            char sBuff[70];
            snprintf(sBuff, 70, "Missing paramater(s) for manSetIR: %s%s%s%s%s", pName?"name ":"", pSlot?"slot ":"", pProtocol?"protocol ":"", pAddress?"address ":"", pCommand?"command ":"", pFlags?"flags ":"");
            Serial.println(sBuff);
            request->send(200, "text/plain", generateClientResponse(sBuff));
            return;
        }        
        
        int slot = strtol(pSlot->value().c_str(), NULL, 10);
        Serial.printf("Parsed slot: %d\n", slot);
        
        decode_type_t protocol = (decode_type_t) strtol(pProtocol->value().c_str(), NULL, 10);
        Serial.printf("Parsed protocol: %d\n", protocol);
        
        int address = strtol(pAddress->value().c_str(), NULL, 16);
        Serial.printf("Parsed address: %x\n", address);
        
        int command = strtol(pCommand->value().c_str(), NULL, 16);
        Serial.printf("Parsed command: %x\n", command);
        
        int flags = strtol(pFlags->value().c_str(), NULL, 16);
        Serial.printf("Parsed flags: %x\n", flags);

        storedIRDataStruct newData = {};
        strcpy(newData.nickname, pName->value().c_str());
        newData.receivedIRData.protocol = protocol;
        newData.receivedIRData.address = address; 
        newData.receivedIRData.command = command;
        newData.receivedIRData.flags = flags;

        Serial.printf("Calling func to save command: %x", newData.receivedIRData.command);
        saveIRToFlash(newData, slot); //TODO unsafe, slot not restricted in range
        request->send(200, "text/plain", generateClientResponse("Saved IR Command"));

    });

    server.on("/armIR", HTTP_GET, [](AsyncWebServerRequest *request){

        int args = request->args();
        for(int i=0;i<args;i++){
            Serial.printf("ARG[%s]: %s\n", request->argName(i).c_str(), request->arg(i).c_str());
        }
        
        const AsyncWebParameter* pName = request->getParam("name", false, false);
         if (!pName){
            Serial.println("Invalid name from get param");
            request->send(200, "text/plain", generateClientResponse("Invalid name from get param"));
            return;
         }
        Serial.printf("Received armIR param for name: %s(%p)\n", pName->value(), pName);

        snprintf(irName, MAX_IR_NAME_SIZE, "%s", pName->value().c_str()); //TODO does buffer size include null term?

        const AsyncWebParameter* pSet = request->getParam("slot", false, false);
         if (!pSet){
            Serial.println("Invalid slot provided for armIR request");
            request->send(200, "text/plain", generateClientResponse("Invalid slot provided for armIR request"));
            return;
         }
        Serial.printf("Received armIR param for set: %s(%p)\n", pSet->value(), pSet);

        uint8_t iSlot = strtol(pSet->value().c_str(), NULL, 10);
        Serial.printf("Parsed slot: %d\n", iSlot);

        Serial.printf("parsed int from set val: %d\n", iSlot);
        armIRReceiver(iSlot);
        request->send(200, "text/plain", generateClientResponse());
    });
    
}

void initIR(){
    IrReceiver.begin(IR_RECEIVE_PIN, ENABLE_LED_FEEDBACK);
    IrReceiver.stop();
    
    Serial.print(F("Ready to receive IR signals of protocols: "));
    printActiveIRProtocols(&Serial);
    Serial.print("at pin ");
    Serial.println(IR_RECEIVE_PIN);
}

void initWiFi(){
    WiFi.mode(WIFI_MODE_APSTA);
    WiFi.softAP("IR_Commander", "beepbeep", 6);
    delay(2000);
    WiFi.softAPConfig(IPAddress(192, 168, 1, 1),  // Static IP
                    IPAddress(192, 168, 1, 1),    // Gateway
                    IPAddress(255, 255, 255, 0));  // Subnet
    WiFi.softAPbandwidth(WIFI_BW_HT20);


    if (getNetworkAuthFromFlash((char*)&ssid, (char*)&ssidPass) 
            || (strlen(ssid) && strlen(ssidPass))){
        setNetwork(ssid, ssidPass, false, true);
    }

    Serial.println("Hotspot Network: IR_Commander");
    Serial.print("Hotspot IP address: ");
    Serial.println(WiFi.softAPIP());
}

void setNetwork(const char* network, const char* passw, bool saveOnSuccess, bool abortIfPreviouslyHung) {
    prf.begin("IRCommander", false);

    Serial.printf("pre_connecting val: %d\n", prf.getBool("SSID_CONNECTING"));

    if (abortIfPreviouslyHung && prf.getBool("SSID_CONNECTING", false)){
        Serial.printf("Previous network connection attempt was failed on an error. Aborting connection to: %s\n", network);
        prf.end();
        return;
    }

    prf.putBool("SSID_CONNECTING", true);
    if (!prf.getBool("SSID_CONNECTING")){
        Serial.println("Failed to store connecting status, aborting network connection attempt");
        prf.end();
        return;
    }

    Serial.printf("Connecting to network: %s:%s\n", network, passw);
    WiFi.begin(network, passw);


    int tryDelay = 500;
    int numberOfTries = 20;
    
    while (true) {

        switch (WiFi.status()) {
            case WL_NO_SSID_AVAIL: 
                Serial.println("[WiFi] SSID not found"); 
                goto CONNECTION_CLEANUP;
            case WL_CONNECT_FAILED:
                Serial.print("[WiFi] Failed - WiFi not connected! Reason: ");
                goto CONNECTION_CLEANUP;
            case WL_CONNECTION_LOST: Serial.println("[WiFi] Connection was lost"); break;
            case WL_SCAN_COMPLETED:  Serial.println("[WiFi] Scan is completed"); break;
            case WL_DISCONNECTED:    Serial.println("[WiFi] WiFi is disconnected"); break;
            case WL_CONNECTED:
                Serial.printf("Connected to network: %s:%s\n", network, passw);
                Serial.print("IP address: ");
                Serial.println(WiFi.localIP());
                // WiFi.setAutoReconnect(true);
                if (saveOnSuccess){
                    saveNetworkAuthToFlash(network, passw);
                    Serial.println("Saved network details");
                }
                goto CONNECTION_CLEANUP;
            default:
                Serial.print("[WiFi] WiFi Status: ");
                Serial.println(WiFi.status());
                break;
        }
        delay(tryDelay);

        if (numberOfTries <= 0) {
            Serial.print("[WiFi] Failed to connect to WiFi!");
            // Use disconnect function to force stop trying to connect
            WiFi.disconnect();
            break;
        } else {
            numberOfTries--;
        }
    }

    CONNECTION_CLEANUP:

    prf.putBool("SSID_CONNECTING", false);

    Serial.printf("post cleanup connecting val: %d\n", prf.getBool("SSID_CONNECTING"));

    if (prf.getBool("SSID_CONNECTING")){
        Serial.println("Failed to clear connecting status");
    }
    prf.end();

    // for (int i = 0; (i < 100) && (WiFi.status() != WL_CONNECTED); i++){
    //  delay(100);
    // }
    
    // if (WiFi.status() == WL_CONNECTED){
    // } else {
    //   Serial.printf("Failed to connect to network: %s:%s\n", network, passw);
    //   Serial.flush();
    //   WiFi.disconnect();
    // }
}

void armIRReceiver(uint8_t pos){
    armTime = millis();
    IrReceiver.start();
    irArmed = pos;
    Serial.print("Armed IR Receiver fro slot: ");
    Serial.println(pos);
}

void saveNetworkAuthToFlash(const char* ssid, const char* pass){
    Serial.printf("Storing network details to flash: %s:%s\n", ssid, pass);
    prf.begin("IRCommander", false);

    Serial.println("Begin save");
    prf.putString("SSID", ssid);
    Serial.printf("Network save verification: %s\n", prf.getString("SSID").c_str());
    
    prf.putString("SSIDPASS", pass);
    Serial.printf("Network pass save verification: %s\n", prf.getString("SSIDPASS").c_str());

    prf.end();
    Serial.printf("Network details saved\n");
}

bool getNetworkAuthFromFlash(char *ssidOut, char *passOut){
    Serial.printf("Fetching network auth details from flash\n");
    prf.begin("IRCommander", false);

    if (!prf.isKey("SSID") || !prf.isKey("SSIDPASS")){
        Serial.printf("No network saved, will try the default network if one is set\n");
        return false;
    }
    snprintf(ssidOut, MAX_SSID_LEN, "%s", prf.getString("SSID").c_str());
    snprintf(passOut, MAX_SSIDPASS_LEN, "%s", prf.getString("SSIDPASS").c_str());

    prf.end();
    Serial.printf("Fetched %s:%s\n", ssidOut, passOut);
    return true;
}

void clearIRSlot(int pos){
    Serial.printf("Clearing IR Slot: %d\n", pos);
    prf.begin("IRCommander", false);

    char keyBuff[10];
    snprintf(keyBuff,10,"%s%d%s","IR",pos,"sz");
    prf.remove(keyBuff);
    snprintf(keyBuff,10,"%s%d","IR",pos);
    prf.remove(keyBuff);

    prf.end();
}

void saveIRToFlash(storedIRDataStruct irds, int pos){
    Serial.printf("Storing command: %x\n", irds.receivedIRData.command);
    prf.begin("IRCommander", false);

    char keyBuff[10];

    snprintf(keyBuff,10,"%s%d%s","IR",pos,"sz");
    Serial.printf("Key: %s\n", keyBuff);
    Serial.printf("put result: %d\n" , prf.putUInt(keyBuff, sizeof(storedIRDataStruct)));

    snprintf(keyBuff,10,"%s%d","IR",pos);
    Serial.printf("Slot %d put result: %d\n" , pos, prf.putBytes(keyBuff, (unsigned char*)&irds, sizeof(storedIRDataStruct)));

    prf.end();
}

bool getIRFromFlash(storedIRDataStruct* irds, int pos){

    prf.begin("IRCommander", false);
    
    uint32_t irDataSz;
    char keyBuff[10];

    snprintf(keyBuff,10,"%s%d%s","IR",pos,"sz");
    irDataSz = prf.getUInt(keyBuff);
    
    if (!irDataSz) return false;

    storedIRDataStruct* irdsBuff = (storedIRDataStruct*)malloc(sizeof(storedIRDataStruct));

    snprintf(keyBuff,10,"%s%d","IR",pos);
    prf.getBytes(keyBuff, (storedIRDataStruct *)irdsBuff, irDataSz);

    memcpy(irds, irdsBuff, sizeof(storedIRDataStruct));

    free(irdsBuff);

    prf.end();
    return true;
}

String generateClientResponse(const char* message, bool includeIrSlots){
    bool firstSlot = true;
    String json = "{ ";

    json += "\"message\" : \"";
    json += message;
    json += "\", \n";

    json += "\"irSlots\" : ";
    
    if (includeIrSlots){
        json += "{";
        for (char i = 0; i < IR_SLOTS; i++){
            //only send real data, not blanks
            storedIRDataStruct iIRSlot;
            if (getIRFromFlash(&iIRSlot, i) && (iIRSlot.rawCodeLength || iIRSlot.receivedIRData.command)){

                if (!firstSlot) json += ", \n";
                firstSlot = false;

                json += " \"" + String((int)i) + "\" : ";   // i: 
                json += "{";   // {

                json += "\"nickname\": ";
                json += "\"" + String(iIRSlot.nickname) + "\", ";

                json += "\"protocol\": ";
                json += "\"" + String(iIRSlot.receivedIRData.protocol) + "\", ";

                json += "\"address\": ";
                
                json += "\"" + String(iIRSlot.receivedIRData.address, 16) + "\", ";

                json += "\"command\": ";
                
                json += "\"" + String(iIRSlot.receivedIRData.command, 16) + "\", ";

                json += "\"flags\": ";
                json += "\"" + String(iIRSlot.receivedIRData.flags) + "\"";
                    
                json += "}";   // }

            }
        }

        json += "}\n";

    } else {
        json += "\"\" \n";
    }
    json += "}";
    return json.c_str();
}

bool storeCode() {
    if (IrReceiver.irparams.rawlen < 4) {
        Serial.print(F("Ignore data with rawlen="));
        Serial.println(IrReceiver.irparams.rawlen);
        return false;
    }
    if (IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_REPEAT) {
        Serial.println(F("Ignore repeat"));
        return false;
    }
    if (IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_AUTO_REPEAT) {
        Serial.println(F("Ignore autorepeat"));
        return false;
    }
    if (IrReceiver.decodedIRData.flags & IRDATA_FLAGS_PARITY_FAILED) {
        Serial.println(F("Ignore parity error"));
        return false;
    }
    if (IrReceiver.decodedIRData.flags & IRDATA_FLAGS_WAS_OVERFLOW) {
        Serial.print(F("Overflow occurred, raw data did not fit into "));
        Serial.print(RAW_BUFFER_LENGTH);
        Serial.println(" byte raw buffer");
        return false;
    }
    
    sCapturedIRData.receivedIRData = IrReceiver.decodedIRData;
    snprintf(sCapturedIRData.nickname, MAX_IR_NAME_SIZE, "%s", irName);

    auto tProtocol = sCapturedIRData.receivedIRData.protocol;
    if (tProtocol == UNKNOWN || tProtocol == PULSE_WIDTH || tProtocol == PULSE_DISTANCE) {
        // TODO: support PULSE_WIDTH and PULSE_DISTANCE with IrSender.write
        sCapturedIRData.rawCodeLength = IrReceiver.irparams.rawlen - 1;
        /*
         * Store the current raw data in a dedicated array for later usage
         */
        IrReceiver.compensateAndStoreIRResultInArray(sCapturedIRData.rawCode);
        /*
         * Print info
         */
        Serial.print(F("Received unknown or pulse width/distance code and store "));
        Serial.print(IrReceiver.irparams.rawlen - 1);
        Serial.print(F(" timing entries as raw in buffer of size "));
        Serial.println(RAW_BUFFER_LENGTH);
        IrReceiver.printIRResultRawFormatted(&Serial, true); // Output the results in RAW format

    } else {
        IrReceiver.printIRResultShort(&Serial);
        IrReceiver.printIRSendUsage(&Serial);
        sCapturedIRData.receivedIRData.flags = 0; // clear flags -esp. repeat- for later sending
        Serial.println();
    }
    
    Serial.printf("Saving IR Command (%#4X) to slot %d\n",irArmed);
    saveIRToFlash(sCapturedIRData, irArmed);
    
    sCapturedIRData = {};
    Serial.printf("Cleared Command: %#4X\n",sCapturedIRData.receivedIRData.command);
    Serial.printf("Get IR result: %d\n||\n",getIRFromFlash(&sCapturedIRData, irArmed));
    Serial.printf("The saved IR Command now reads: %#4X\n",sCapturedIRData.receivedIRData.command);
    Serial.println(generateClientResponse(""));

    return true;
}

//TODO protect from undefined data
void sendCode(storedIRDataStruct *aIRDataToSend) {
    Serial.printf("Sending command: 0x%x\n", aIRDataToSend->receivedIRData.command);
    auto tProtocol = aIRDataToSend->receivedIRData.protocol;
    if (tProtocol == UNKNOWN || tProtocol == PULSE_WIDTH || tProtocol == PULSE_DISTANCE /* i.e. raw */) {
        // Assume 38 KHz
        IrSender.sendRaw(aIRDataToSend->rawCode, aIRDataToSend->rawCodeLength, 38);

        Serial.print(F("raw "));
        Serial.print(aIRDataToSend->rawCodeLength);
        Serial.println(F(" marks or spaces"));
    } else {
        /*
         * Use the write function, which does the switch for different protocols
         */
        Serial.printf("Sending IR:\n  Protocol: %d\n  Address: %x\n  Command: %x\n  Flags: %o\n", (int)(aIRDataToSend->receivedIRData.protocol), (int)(aIRDataToSend->receivedIRData.address), (int)(aIRDataToSend->receivedIRData.command), (int)(aIRDataToSend->receivedIRData.flags));
        IrSender.write(&aIRDataToSend->receivedIRData);
        printIRDataShort(&Serial, &aIRDataToSend->receivedIRData);
    }
}

void sendCodeFromFlash(uint8_t pos){
    storedIRDataStruct ir;
    getIRFromFlash(&ir,pos);
    sendCode(&ir);
}

