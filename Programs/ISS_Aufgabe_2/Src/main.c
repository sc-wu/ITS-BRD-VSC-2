/**
 ******************************************************************************
 * @file    main.c
 * @author  Tobias De Gasperis
 *          HAW-Hamburg
 *          Labor für technische Informatik
 *          Berliner Tor  7
 *          D-20099 Hamburg
 * @version 1.0
 *
 * @date    29. April 2022
 * @brief   Rahmen fuer den Zugriff auf das Nucleo IKS01A3-Sensor-Board
 *
 ******************************************************************************
 */

#include <stdint.h>
#include <stdio.h>
#include "stm32f429xx.h"
#include "stm32f4xx_hal.h"
#include "init.h"
#include "delay.h"
#include "LCD_GUI.h"
#include "LCD_Demos.h"
#include "lcd.h"
#include "fontsFLASH.h"
#include "LCD_Touch.h"
#include "error.h"
#include "iks01a3.h"
#include "timer.h"
#include <math.h>
#include <stdlib.h>

#define NUMBER_OF_AXES 3
#define SIZE_OF_BUFFER 32
#define SIZE_OF_STRING 64
#define DECIMAL_DIGITS 2
#define PUFFER_GROESSE 1024

/* Helper function for printing floats & doubles
 * @attention
 *
 * <h2><center>&copy; COPYRIGHT(c) 2019 STMicroelectronics</center></h2>
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *   1. Redistributions of source code must retain the above copyright notice,
 *      this list of conditions and the following disclaimer.
 *   2. Redistributions in binary form must reproduce the above copyright notice,
 *      this list of conditions and the following disclaimer in the documentation
 *      and/or other materials provided with the distribution.
 *   3. Neither the name of STMicroelectronics nor the names of its contributors
 *      may be used to endorse or promote products derived from this software
 *      without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 *  SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 ******************************************************************************
 */
char *print_double(char *str, double v, int decimalDigits)
{
    int i = 1;
    int intPart, fractPart;
    int len;
    char *ptr;

    /* prepare decimal digits multiplicator */
    for (; decimalDigits != 0; i *= 10, decimalDigits--);

    /* calculate integer & fractional parts */
    intPart = (int)v;
    fractPart = (int)((v - (double)(int)v) * i);

    /* fill in integer part */
    sprintf(str, "%i.", intPart);

    /* prepare fill in of fractional part */
    len = strlen(str);
    ptr = &str[len];

    /* fill in leading fractional zeros */
    for (i /= 10; i > 1; i /= 10, ptr++) {
        if (fractPart >= i) {
            break;
        }
        *ptr = '0';
    }

    /* fill in (rest of) fractional part */
    sprintf(ptr, "%i", fractPart);

    return str;
}

// 3.1 a)
int kontinuierlicher_datenstrom()
{
	int32_t axes[NUMBER_OF_AXES] = {0};

	while (1) {
		acc_gyro.get_a_axes(axes);
		printf("%6d %6d %6d ", axes[0], axes[1], axes[2]); // LSM6DSO [acc/mg]

		acc_gyro.get_g_axes(axes);
		printf("%6d %6d %6d ", axes[0], axes[1], axes[2]); // LSM6DSO [gyro/mdps]

		accelerometer.get_a_axes(axes);
		printf("%6d %6d %6d ", axes[0], axes[1], axes[2]); // LIS2DW12 [acc/mg]

		magnetometer.get_m_axes(axes);
		printf("%6d %6d %6d", axes[0], axes[1], axes[2]); // LIS2MDL [mag/mgauss]

		printf("\r\n");

		//delay(1500);
	}
}

#define M_PI 3.141592654

#define GRAD_180 180.0
#define GRAD_45 45.0

#define WERT_MIN -100
#define WERT_MAX 100

void joystick_beschleunigungssensor()
{
	int32_t axes[NUMBER_OF_AXES] = {0};

	int32_t x_acc;
	int32_t y_acc;
	int32_t z_acc;

	while (1) {
		acc_gyro.get_a_axes(axes); // LSM6DSO [acc/mg]

		x_acc = axes[0];
		y_acc = axes[1];
		z_acc = axes[2];

		// Umrechnung in Grad
		double x_winkel = atan((double)x_acc / (double)z_acc) * GRAD_180 / M_PI;
    	double y_winkel = atan((double)y_acc / (double)z_acc) * GRAD_180 / M_PI;

		// Skalierung auf -100 bis 100 Bereich
		double x_val = x_winkel * (WERT_MAX / GRAD_45);
		double y_val = y_winkel * (WERT_MAX / GRAD_45);

		// Begrenzen auf -100 bis 100
		double x_beg = fmin(fmax(x_val, WERT_MIN), WERT_MAX);
		double y_beg = fmin(fmax(y_val, WERT_MIN), WERT_MAX);

		printf("%6f %6f\r\n", x_beg, y_beg);
	}
}

void joystick_gyroskop()
{
	int32_t axes[NUMBER_OF_AXES] = {0};

	int32_t x_gyro;
	int32_t y_gyro;

	double x_sum = 0;
	double y_sum = 0;

	uint32_t zeit_jetzt;
	uint32_t zeit_start = getTimeStamp();
	double zeit_diff_s;

	while (1) {
		acc_gyro.get_g_axes(axes); // LSM6DSO [gyro/mdps]

		// Zeitdifferenz pro Messdurchlauf messen
		zeit_jetzt = getTimeStamp();
		zeit_diff_s = (zeit_jetzt - zeit_start) / ((double)TICKS_PER_US * 1000000.0);
		zeit_start = zeit_jetzt;

		// Umwandlung von Milligrad in Grad
		x_gyro = axes[0] / 1000;
		y_gyro = axes[1] / 1000;

		// Skalierung auf die tatsächliche gebrauchte Zeit
		double x_deg = zeit_diff_s * x_gyro;
		double y_deg = zeit_diff_s * y_gyro;

		// Winkel pro Sekunde Summieren um absoluten Winkel zu bestimmen
		x_sum += x_deg;
		y_sum += y_deg;
		
		// Skalierung auf -100 bis 100 Bereich
		double x_val = x_sum * (WERT_MAX / GRAD_45);
		double y_val = y_sum * (WERT_MAX / GRAD_45);

		// Begrenzen auf -100 bis 100
		double x_beg = fmin(fmax(x_val, WERT_MIN), WERT_MAX);
		double y_beg = fmin(fmax(y_val, WERT_MIN), WERT_MAX);

		printf("%6f %6f\r\n", x_beg, y_beg);
	}
}

// 3.1 c)
void werte_puffern_und_ausgeben()
{
	int32_t axes[NUMBER_OF_AXES] = {0};
	static int16_t puffer[PUFFER_GROESSE][12];
	static uint32_t zeitstempel[PUFFER_GROESSE];

	printf("Werte Sammeln...\n");

	GPIOD->BSRR = (uint16_t)1; // LED_D8 AN

	for (int i = 0; i < PUFFER_GROESSE; ++i)
	{
		zeitstempel[i] = getTimeStamp();

		acc_gyro.get_a_axes(axes); // LSM6DSO [acc/mg]
		puffer[i][0] = (int16_t) axes[0];
		puffer[i][1] = (int16_t) axes[1];
		puffer[i][2] = (int16_t) axes[2];

		acc_gyro.get_g_axes(axes); // LSM6DSO [gyro/mdps]
		puffer[i][3] = (int16_t) axes[0];
		puffer[i][4] = (int16_t) axes[1];
		puffer[i][5] = (int16_t) axes[2];

		accelerometer.get_a_axes(axes); // LIS2DW12 [acc/mg]
		puffer[i][6] = (int16_t) axes[0];
		puffer[i][7] = (int16_t) axes[1];
		puffer[i][8] = (int16_t) axes[2];

		magnetometer.get_m_axes(axes); // LIS2MDL [mag/mgauss]
		puffer[i][9] = (int16_t) axes[0];
		puffer[i][10] = (int16_t) axes[1];
		puffer[i][11] = (int16_t) axes[2];
	}

	GPIOD->BSRR = (uint16_t)1 << 16; // LED_D8 AUS

	printf("Gesamelt!\n");

	// Seriell ausgeben
	for (unsigned int i = 0; i < PUFFER_GROESSE; ++i)
	{

		printf("%6d ", zeitstempel[i] / TICKS_PER_US); // Zeitstempel ausgeben

		if (i > 0)
		{
			printf("%6d ", (zeitstempel[i] - zeitstempel[i - 1]) / TICKS_PER_US); // Zeitstempel Differenz ausgeben
		} else { 
			printf("%6d ", 0); // Zeitstempel initiale Differenz ausgeben
		}
		
		for (int ii = 0; ii < 12; ++ii)
		{
			printf("%6d ", puffer[i][ii]);
		}

		printf("\r\n");
	}
}

/**
  * @brief  Main program
  * @param  None
  * @retval None
  */
int main(void){

	static IKS01A3_SENSORS_t iks;
	uint8_t id = 0;
	int32_t axes[NUMBER_OF_AXES] = {0};
	float value1 = 0.0f;
	float value2 = 0.0f;
	char string[SIZE_OF_STRING] = {0};
	char buffer1[SIZE_OF_BUFFER] = {0};
	char buffer2[SIZE_OF_BUFFER] = {0};

	initITSboard();                 // Initialisierung des ITS Boards
	GUI_init(DEFAULT_BRIGHTNESS);   // Initialisierung des LCD Boards mit Touch
	TP_Init(false);                 // Initialisierung des LCD Boards mit Touch
	initTimer();

	if (!checkVersionFlashFonts()) {
	    // Ueberpruefe Version der Fonts im Flash passt nicht zur Software Version
		Error_Handler();
	}

	lcdPrintlnS("Nucleo IKS01A3");
	lcdPrintlnS("");
	lcdPrintlnS("");

	acc_gyro.init(&iks.acc_gyro);
	accelerometer.init(&iks.acc);
	magnetometer.init(&iks.mag);
	hum_temp.init(&iks.hum_temp);
	press_temp.init(&iks.press_temp);
	temp.init(&iks.temp);

	acc_gyro.enable_acc();
	acc_gyro.enable_gyr();
	accelerometer.enable_acc();
	magnetometer.enable_mag();
	hum_temp.enable_hum();
	hum_temp.enable_temp();
	press_temp.enable_press();
	press_temp.enable_temp();
	temp.enable_temp();

	printf("\r\n--- Starting new run ---\r\n");

	acc_gyro.read_id(&id);
	snprintf(string, sizeof(string), "LSM6DSO accelerometer & gyroscope = 0x%X", id);
	printf("%s\r\n", string);
	lcdPrintlnS(string);

	accelerometer.read_id(&id);
	lcdPrintlnS("");
	snprintf(string, sizeof(string), "LIS2DW12 accelerometer            = 0x%X", id);
	printf("%s\r\n", string);
	lcdPrintlnS(string);

	magnetometer.read_id(&id);
	lcdPrintlnS("");
	snprintf(string, sizeof(string), "LIS2MDL magnetometer              = 0x%X", id);
	printf("%s\r\n", string);
	lcdPrintlnS(string);

	hum_temp.read_id(&id);
	lcdPrintlnS("");
	snprintf(string, sizeof(string), "HTS221  humidity & temperature    = 0x%X", id);
	printf("%s\r\n", string);
	lcdPrintlnS(string);

	press_temp.read_id(&id);
	lcdPrintlnS("");
	snprintf(string, sizeof(string), "LPS22HH  pressure & temperature   = 0x%X", id);
	printf("%s\r\n", string);
	lcdPrintlnS(string);

	temp.read_id(&id);
	lcdPrintlnS("");
	snprintf(string, sizeof(string), "STTS751 temperature               = 0x%X", id);
	printf("%s\r\n", string);
	lcdPrintlnS(string);

	printf("LSM6DSO [acc/mg], LSM6DSO [gyro/mdps], LIS2DW12 [acc/mg], LIS2MDL [mag/mgauss]\n");

	// kontinuierlicher_datenstrom();

	joystick_gyroskop();

	// while (1) {
	// 	werte_sammeln_und_ausgeben();
	// 	printf("=========================================================");
	// }

	uint8_t res = 0;

	while (1) {
		// GPIOD->BSRR = (uint16_t)1; // LED_D8 AN

		// acc_gyro.pLsm6dso_obj->IO.ReadReg(0x6C, 0x0F, &res, 1);

		// GPIOD->BSRR = (uint16_t)1 << 16; // LED_D8 AUS


		// printf("%d\n", res);

		// delay(100);
	}
}

// EOF
