#include <cstdint>
#include <cstring>
#include <thread>
#include <iostream>
#include <algorithm>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include "broker.hpp"
#include "accelerometer.hpp"

// Initialize SPI bus
void Accelerometer::initSPI(std::string path_name) {
    fd = open(path_name.c_str(), O_RDWR);
}

// Read from register
int Accelerometer::readReg(uint8_t reg, uint8_t nbytes) {
    if (nbytes > MAXBUFSIZE) {
        return -1;
    }

    uint8_t buf[nbytes+1] = {0};

    buf[0] = reg | BMI160_READ_BIT;

    tx[0].tx_buf = (__u64)buf;
    tx[0].rx_buf = (__u64)buf;
    tx[0].len = (__u32)nbytes + 1;
    tx[0].cs_change = 0;
    tx[0].delay_usecs = 0;
    tx[0].speed_hz = SPI_SPEED;
    tx[0].bits_per_word = SPI_BITS_PER_WORD;

    if (ioctl(fd, SPI_IOC_MESSAGE(1), &tx) < 0) {
        perror("ioctl()");
        close(fd);
        exit(EXIT_FAILURE);
    }

    for (uint8_t i = 0; i < nbytes; ++i) {
        buffer[i] = buf[i+1];
    }
    return 0;
}

// Write to register
int Accelerometer::writeReg(uint8_t reg, uint8_t data) {
    uint8_t buf[2] = {0};

    buf[0] = reg;
    buf[1] = data;

    tx[0].tx_buf = (__u64)buf;
    tx[0].rx_buf = (__u64)buf;
    tx[0].len = (__u32)sizeof(buf);
    tx[0].cs_change = 0;
    tx[0].delay_usecs = 0;
    tx[0].speed_hz = SPI_SPEED;
    tx[0].bits_per_word = SPI_BITS_PER_WORD;

    if (ioctl(fd, SPI_IOC_MESSAGE(1), &tx) < 0) {
        perror("ioctl()");
        close(fd);
        exit(EXIT_FAILURE);
    }

    return 0;
}

//Turn on accelerometer
void Accelerometer::startAccel(void) {
    memset(&tx, 0, sizeof(tx));
    memset(&buffer, 0, sizeof(buffer));

    if (writeReg(BMI160_CMD_REG, 0x11) < 0) {
        std::cerr << "writeReg() failed\n";
        close(fd);
        exit(EXIT_FAILURE);
    }
    // Sleep to allow gyro to start up
    usleep(100000);
}

// Check if accelerometer data is available
bool Accelerometer::isAccelDataAvailable(void) {
    memset(&tx, 0, sizeof(tx));
    memset(&buffer, 0, sizeof(buffer));

    if (readReg(BMI160_STATUS_REG, 1) < 0) {
        std::cerr << "readReg() failed\n";
        close(fd);
        exit(EXIT_FAILURE);
    }
    return (buffer[0] & 0x80) == 0x80;
}

// Read accelerometer data (6 bytes)
void Accelerometer::readAccel(void) {
    memset(&tx, 0, sizeof(tx));
    memset(&buffer, 0, sizeof(buffer));

    if (readReg(BMI160_ACCEL_REG, 6) < 0) {
        std::cerr << "readReg() failed\n";
        close(fd);
        exit(EXIT_FAILURE);
    }
}

Accelerometer::Accelerometer(std::string path_name)
{
    initSPI(path_name);

    startAccel();

    isActive = true;
}

Accelerometer::~Accelerometer()
{
    isActive = false;
    close(fd);
}

void Accelerometer::accelerometerThread()
{
    char buf[16];
    while (isActive)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        // Check if Accelerometer data is available
        while ( !isAccelDataAvailable() ) 
        {
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
        readAccel();
        // in while loop. Sleep for 100 
        // microseconds, if not

        // Read acceleration

        // Convert to doubles (x,y,z)
        double x = (double)(((int16_t)(buffer[1] << 8 | buffer[0])) / BMI160_ACCEL_SENS);
        double y = (double)(((int16_t)(buffer[3] << 8 | buffer[2])) / BMI160_ACCEL_SENS);
        double z = (double)(((int16_t)(buffer[5] << 8 | buffer[4])) / BMI160_ACCEL_SENS);
        // Encode data
        
        // Create message & publish
        auto accl_message = std::make_unique<Message>("accl", Message::encodeAccelerometerData(x, y, z));
        Broker::getInstance().publish(std::move(accl_message));
    }
}
