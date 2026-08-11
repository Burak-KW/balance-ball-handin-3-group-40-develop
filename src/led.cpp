#include "led.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <iostream>

Led::Led(std::string path_name) {
    fd = open(path_name.c_str(), O_WRONLY);
    if (fd < 0) {
        std::cerr << "Failed to open " << path_name << std::endl;
        throw std::runtime_error("Cannot open LED device");
    }
}

Led::~Led() {
    if (fd >= 0) {
        close(fd);
    }
}

void Led::on() {
    write(fd, "1", 1);
}

void Led::off() {
    write(fd, "0", 1);
}

void Led::onMessage(const Message& msg) {
    if (msg.topic.compare("boundary") == 0) {
        int value = std::stoi(msg.data);
        if (value == 1) {
            on();
        } else {
            off();
        }
    }
}
