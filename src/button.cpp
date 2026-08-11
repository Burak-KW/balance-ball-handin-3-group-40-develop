#include "button.hpp"
#include "broker.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
#include <thread>
#include <chrono>

// Task 1: Constructor - open device node and store file descriptor
Button::Button(std::string path_name, int gpio) 
    : gpio(gpio), isActive(true)
{
    fd = open(path_name.c_str(), O_RDONLY);
    if (fd < 0) {
        std::cerr << "Failed to open " << path_name << std::endl;
        throw std::runtime_error("Cannot open button device");
    }
}

// Task 2: Destructor - close device node (RAII)
Button::~Button()
{
    isActive = false;
    if (fd >= 0) {
        close(fd);
    }
}

// Task 3: buttonThread - read button, create message, publish to Broker
void Button::ButtonThread()
{
    auto& broker = Broker::getInstance();
    
    while (isActive) {
        // Run at fixed interval
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        // Read the button value using Posix read()
        char buf[16];
        lseek(fd, 0, SEEK_SET);
        int n = read(fd, buf, sizeof(buf));
        
        if (n > 0) {
            buf[n] = '\0';
            int value = std::stoi(buf);
            
            // Create button message with topic "btn"
            // encodeButtonData takes gpio and value
            std::string data = Message::encodeButtonData(gpio, value);
            
            // Create message using std::make_unique
            auto msg = std::make_unique<Message>("btn", data);
            
            // Publish using std::move to transfer ownership
            broker.publish(std::move(msg));
        }
    }
}
