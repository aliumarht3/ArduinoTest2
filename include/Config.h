#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// -----------------------------
// Pin Configuration
// -----------------------------
#define RED_LED 9
#define GREEN_LED 8

#define DOOR_LOCK 22
#define DOOR_LOCK_2 26
#define DOOR_LOCK_3 27

#define PUMP_RELAY 24
#define PUMP_GPIO2 25

#define ULTRASONIC_SMALL_TRIG 10
#define ULTRASONIC_SMALL_ECHO 11

#define ULTRASONIC_RES_TRIG 12
#define ULTRASONIC_RES_ECHO 13

#define DOOR_SENSOR_TOP 23
#define DOOR_SENSOR_GPIO2 7
#define DOOR_SENSOR_GPIO3 6

// -----------------------------
// Constants
// -----------------------------
#define MAX_DISTANCE 200
#define SMALL_TANK_THRESHOLD 10
#define RESERVOIR_HIGH 20
#define RESERVOIR_HIGH_HIGH 13
#define FINAL_WEIGHT_THRESHOLD 0.25

#endif