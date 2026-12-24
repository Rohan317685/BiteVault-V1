#include "ch32fun.h"
#include "fsusb.h"
#include <stdio.h>

// use defines to make more meaningful names for our GPIO pins
#define PIN_1 PA1
#define PIN_BUTTON PA0

int main()
{
	SystemInit();

	funGpioInitAll(); // Enable GPIOs
    USBFSSetup();
	
	funPinMode( PIN_1,     GPIO_Speed_10MHz | GPIO_CNF_OUT_PP ); // Set PIN_1 to output

	while(1)
	{
		funDigitalWrite( PIN_1,     FUN_HIGH ); // Turn on PIN_1
		Delay_Ms( 250 );
		funDigitalWrite( PIN_1,     FUN_LOW );  // Turn off PIN_1
		Delay_Ms( 250 );
	}
}
