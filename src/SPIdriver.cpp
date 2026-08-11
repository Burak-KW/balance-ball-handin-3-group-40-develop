#include "SPIdriver.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>
#include <cstring>
#include <iostream>
#include <vector>
#include <thread>
#include <chrono>

SPIDriver::SPIDriver(const char *spi_device) {
    // open spidev node
    fd_ = open(spi_device, O_RDWR);
    if (fd_ < 0) {
        perror("Failed to open SPI device");
        return;
    }

    // set SPI mode
    if (ioctl(fd_, SPI_IOC_WR_MODE, &mode_) < 0) {
        perror("Failed to set SPI mode");
        close(fd_);
        fd_ = -1;
        return;
    }

    // set bits per word
    if (ioctl(fd_, SPI_IOC_WR_BITS_PER_WORD, &bits_) < 0) {
        perror("Failed to set bits per word");
        close(fd_);
        fd_ = -1;
        return;
    }

    // set SPI speed
    if (ioctl(fd_, SPI_IOC_WR_MAX_SPEED_HZ, &speed_) < 0) {
        perror("Failed to set SPI speed");
        close(fd_);
        fd_ = -1;
        return;
    }
    
    std::cout << "SPIDriver initialized successfully" << std::endl;
}

SPIDriver::~SPIDriver() {
    // close spidev node
    if (fd_ >= 0) {
        close(fd_);
    }
}

int8_t SPIDriver::transfer(const uint8_t *tx_buffer, uint8_t *rx_buffer,
                          uint16_t length) {
    struct spi_ioc_transfer tr;
    memset(&tr, 0, sizeof(tr));
    tr.tx_buf = reinterpret_cast<unsigned long>(tx_buffer);
    tr.rx_buf = reinterpret_cast<unsigned long>(rx_buffer);
    tr.len = length;
    tr.delay_usecs = 0;
    tr.speed_hz = speed_;
    tr.bits_per_word = bits_;

    if (ioctl(fd_, SPI_IOC_MESSAGE(1), &tr) < 0) {
        perror("SPI transfer failed");
        return 1;
    }

    return 0;
}

int8_t SPIDriver::write(const uint8_t slaveAddress, const uint8_t *buf,
                       const uint16_t length) {
    // prepare tx buffer: register address + data
    std::vector<uint8_t> tx_buffer(length + 1);
    std::vector<uint8_t> rx_buffer(length + 1);
    
    // first byte is register address (WITHOUT read bit for write)
    tx_buffer[0] = slaveAddress & 0x7F;  // make sure read bit is cleared
    
    // copy data to write
    std::memcpy(tx_buffer.data() + 1, buf, length);
    
    // DEBUG
    std::cout << "SPI Write: reg=0x" << std::hex << (int)slaveAddress 
              << " data=0x" << (int)buf[0] << std::dec << std::endl;
    
    // perform SPI transfer
    return transfer(tx_buffer.data(), rx_buffer.data(), tx_buffer.size());
}

int8_t SPIDriver::read(const uint8_t slaveAddress, uint8_t *buf,
                      const uint16_t length) {
    // BMI160 SPI read requires: [reg_addr | 0x80] [dummy_byte] [data...]
    std::vector<uint8_t> tx_buffer(length + 2, 0x00);
    std::vector<uint8_t> rx_buffer(length + 2);
    
    // first byte is register address with read bit set (0x80)
    tx_buffer[0] = slaveAddress | 0x80;
    
    // DEBUG
    std::cout << "SPI Read: reg=0x" << std::hex << (int)slaveAddress 
              << " tx[0]=0x" << (int)tx_buffer[0] << std::dec << std::endl;
    
    // perform SPI transfer
    int8_t result = transfer(tx_buffer.data(), rx_buffer.data(), tx_buffer.size());
    
    // DEBUG: print received bytes
    std::cout << "RX bytes: ";
    for (size_t i = 0; i < rx_buffer.size(); i++) {
        std::cout << "0x" << std::hex << (int)rx_buffer[i] << " ";
    }
    std::cout << std::dec << std::endl;
    
    if (result == 0) {
        // copy received data (skip first TWO dummy bytes)
        std::memcpy(buf, rx_buffer.data() + 2, length);
    }
    
    return result;
}



void SPIDriver::spi_delayMicroseconds(uint32_t us) {
    std::this_thread::sleep_for(std::chrono::microseconds(us));
}
