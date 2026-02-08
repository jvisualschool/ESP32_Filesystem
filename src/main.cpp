#include <Arduino.h>
#include <FS.h>
#include <SPIFFS.h>
#include <LittleFS.h>
#include <FFat.h>
#include <vector>

void listDir(fs::FS &fs, const char * dirname, uint8_t levels){
    Serial.printf("Listing directory: %s\r\n", dirname);

    File root = fs.open(dirname);
    if(!root){
        Serial.println("- failed to open directory");
        return;
    }
    if(!root.isDirectory()){
        Serial.println(" - not a directory");
        return;
    }

    File file = root.openNextFile();
    while(file){
        if(file.isDirectory()){
            Serial.print("  DIR : ");
            Serial.println(file.name());
            if(levels){
                listDir(fs, file.name(), levels -1);
            }
        } else {
            Serial.print("  FILE: ");
            Serial.print(file.name());
            Serial.print("\tSIZE: ");
            Serial.println(file.size());
        }
        file = root.openNextFile();
    }
}

unsigned long benchmarkWrite(fs::FS &fs, const char * path, uint8_t * buf, size_t size, int iterations) {
    unsigned long start = millis();
    for (int i = 0; i < iterations; i++) {
        File file = fs.open(path, FILE_WRITE);
        if(!file){
            Serial.println("- failed to open file for writing");
            return 0;
        }
        file.write(buf, size);
        file.close();
    }
    return millis() - start;
}

unsigned long benchmarkRead(fs::FS &fs, const char * path, uint8_t * buf, size_t size, int iterations) {
    // Ensure file exists first for fair read test
    File fileStart = fs.open(path, FILE_WRITE);
    fileStart.write(buf, size);
    fileStart.close();

    unsigned long start = millis();
    for (int i = 0; i < iterations; i++) {
        File file = fs.open(path);
        if(!file){
            Serial.println("- failed to open file for reading");
            return 0;
        }
        while(file.available()){
            file.read(buf, size);
        }
        file.close();
    }
    return millis() - start;
}

void runBenchmark(const char* fsName, fs::FS &fs, const char* label) {
    Serial.printf("\n--- Benchmarking %s (%s) ---\n", fsName, label);
    
    // Test Config
    const int largeFileSize = 100 * 1024; // 100KB
    const int smallFileCount = 50; 
    uint8_t *largeBuf = (uint8_t*) malloc(largeFileSize);
    
    if(!largeBuf){
        Serial.println("Failed to allocate memory for benchmark");
        return;
    }
    
    // Fill buffer with random data
    for(int i=0; i<largeFileSize; i++) largeBuf[i] = (uint8_t)random(255);

    // 1. Large File Write
    String largePath = "/large_test.bin";
    unsigned long t_write = millis();
    File f = fs.open(largePath.c_str(), FILE_WRITE);
    f.write(largeBuf, largeFileSize);
    f.close();
    unsigned long duration_write = millis() - t_write;
    float speed_write = (largeFileSize / 1024.0) / (duration_write / 1000.0);
    Serial.printf("[WRITE] 100KB: %lu ms (%.2f KB/s)\n", duration_write, speed_write);

    // 2. Large File Read
    unsigned long t_read = millis();
    f = fs.open(largePath.c_str(), FILE_READ);
    f.read(largeBuf, largeFileSize);
    f.close();
    unsigned long duration_read = millis() - t_read;
    float speed_read = (largeFileSize / 1024.0) / (duration_read / 1000.0);
    Serial.printf("[READ]  100KB: %lu ms (%.2f KB/s)\n", duration_read, speed_read);
    
    // Clean up large file
    fs.remove(largePath.c_str());

    // 3. Small Files Creation (Latency)
    char path[32];
    unsigned long t_create = millis();
    for(int i=0; i<smallFileCount; i++){
        sprintf(path, "/file_%d.txt", i);
        File sf = fs.open(path, FILE_WRITE);
        sf.print("test");
        sf.close();
    }
    unsigned long duration_create = millis() - t_create;
    Serial.printf("[CREATE] %d small files: %lu ms (%.2f ms/file)\n", smallFileCount, duration_create, (float)duration_create/smallFileCount);

    // 4. Small Files Delete
    unsigned long t_delete = millis();
    for(int i=0; i<smallFileCount; i++){
        sprintf(path, "/file_%d.txt", i);
        fs.remove(path);
    }
    unsigned long duration_delete = millis() - t_delete;
    Serial.printf("[DELETE] %d small files: %lu ms (%.2f ms/file)\n", smallFileCount, duration_delete, (float)duration_delete/smallFileCount);

    free(largeBuf);
    Serial.printf("-----------------------------------\n");
}

void setup() {
    Serial.begin(115200);
    // Wait for serial to connect (important for native USB on S3)
    unsigned long startWait = millis();
    while (!Serial && millis() - startWait < 5000); 
    
    delay(1000);
    Serial.println("\n\n=== ESP32 File System Benchmark ===");

    // Mount SPIFFS
    Serial.println("Mounting SPIFFS...");
    if(!SPIFFS.begin(true, "/spiffs", 10, "spiffs")){
        Serial.println("SPIFFS Mount Failed");
    } else {
        Serial.println("SPIFFS Mounted");
    }

    // Mount LittleFS
    Serial.println("Mounting LittleFS...");
    if(!LittleFS.begin(true, "/littlefs", 10, "littlefs")){
        Serial.println("LittleFS Mount Failed. Attempting to format...");
        if(LittleFS.format()){
            Serial.println("LittleFS Formatted successfully");
            if(LittleFS.begin(false, "/littlefs", 10, "littlefs")){
                 Serial.println("LittleFS Mounted after format");
            }
        } else {
            Serial.println("LittleFS Format Failed");
        }
    } else {
        Serial.println("LittleFS Mounted");
    }

    // Mount FFat
    Serial.println("Mounting FFat...");
    if(!FFat.begin(true, "/ffat", 10, "ffat")){
        Serial.println("FFat Mount Failed. Attempting to format (this may take a minute)...");
        if(FFat.format()){
            Serial.println("FFat Formatted successfully");
            if(FFat.begin()){
                Serial.println("FFat Mounted after format");
            }
        } else {
            Serial.println("FFat Format Failed");
        }
    } else {
        Serial.println("FFat Mounted");
    }
    
    delay(1000);

    runBenchmark("SPIFFS", SPIFFS, "spiffs");
    runBenchmark("LittleFS", LittleFS, "littlefs");
    runBenchmark("FFat", FFat, "ffat");

    Serial.println("\nBenchmark Complete.");
}

void loop() {
    delay(1000);
}
