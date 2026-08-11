#include <iostream>
#include <cmath>
#include "display.hpp"
#include "bitmaps.hpp"
#include "message.hpp"
#include "broker.hpp"
#include "game_control.hpp"
#include "game_state.hpp"

static const int ballCenterPosX = 64;
static const int ballCenterPosY = 16;

GameControl::GameControl(Display& display) : display(&display) {
    gameState.ball_x = ballCenterPosX;
    gameState.ball_y = ballCenterPosY;
    gameState.score = 0;
    display.drawDisplay(gameState);
}

void GameControl::handleAccelerometer(const std::string& data) {
    const int speed = 2;
    const double hysteresis = 0.5;
    double x, y, z;

    Message::decodeAccelerometerData(data, &x, &y, &z);

    // update ball position (your existing code)
    if (y > hysteresis) {
        gameState.ball_x -= speed;
    }
    else if (y < -hysteresis) {
        gameState.ball_x += speed;
    }

    if (x > hysteresis) {
        gameState.ball_y -= speed;
    }
    else if (x < -hysteresis) {
        gameState.ball_y += speed;
    }

    // update score (your existing code)
    if (gameState.ball_x >= 0 && gameState.ball_x <= 120 &&
        gameState.ball_y >= 0 && gameState.ball_y <= 24) {
        if (std::abs(x) > hysteresis || std::abs(y) > hysteresis) {
            gameState.score += (std::abs(x) + std::abs(y)) * 100;
        }
    }

    // NEW: Check boundary and publish boundary message
    auto& broker = Broker::getInstance();
    int boundary_value = 0;
    
    // ball is 8x8 pixels, screen is 128x32
    // boundary check: outside if x < 0 or x > 120 or y < 0 or y > 24
    if (gameState.ball_x < 0 || gameState.ball_x > 120 || 
        gameState.ball_y < 0 || gameState.ball_y > 24) {
        boundary_value = 1;
    }
    
    // publish boundary message
    std::string boundary_data = std::to_string(boundary_value);
    auto boundary_msg = std::make_unique<Message>("boundary", boundary_data);
    broker.publish(std::move(boundary_msg));

    display->drawDisplay(gameState);
}


void GameControl::handleButton(const std::string& data) {
    int gpio, value;
    Message::decodeButtonData(data, &gpio, &value);

    // button is active low, so 0 = pressed
    if (value == 0) {
        std::cout << "RESET" << std::endl;
        
        // center ball
        gameState.ball_x = ballCenterPosX;
        gameState.ball_y = ballCenterPosY;
        
        // reset score
        gameState.score = 0;
        
        // redraw display
        display->drawDisplay(gameState);
    }
}

void GameControl::onMessage(const Message& msg) {
    if (msg.topic.compare("btn") == 0) {
        handleButton(msg.data);
    }
    else if (msg.topic.compare("accl") == 0) {
        handleAccelerometer(msg.data);
    }
    else if (msg.topic.compare("boundary") == 0) {
        handleBoundary(msg.data);
    }
}

void GameControl::handleBoundary(const std::string& data) {
    int value = std::stoi(data);
    
    if (value == 1) {
        gameState.score -= 1000;
        if (gameState.score < 0) {
            gameState.score = 0;  // don't go negative
        }
    }
}
