/*
 *   Copyright (C) 2016,2017,2018,2020,2021,2023,2025 by Jonathan Naylor G4KLX & Tony Corbett G0WFV
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program; if not, write to the Free Software
 *   Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#if defined(USE_HD44780)

#include "HD44780.h"
#include "Utils.h"
#include "Log.h"

#include <wiringPi.h>
#include <softPwm.h>
#include <lcd.h>
#include <pthread.h>

#include <cstdio>
#include <cassert>
#include <cstring>

const char*        LISTENING = "Listening                               ";
const std::string& DEADSPACE = "                                        ";

char        m_buffer1[128U];
char        m_buffer2[128U];
char        m_buffer3[128U];
char        m_buffer4[128U];

const unsigned int DSTAR_RSSI_COUNT = 3U;    // 3 * 420ms = 1260ms 
const unsigned int DMR_RSSI_COUNT   = 4U;    // 4 * 360ms = 1440ms 
const unsigned int YSF_RSSI_COUNT   = 13U;   // 13 * 100ms = 1300ms 
const unsigned int P25_RSSI_COUNT   = 7U;    // 7 * 180ms = 1260ms
const unsigned int NXDN_RSSI_COUNT  = 28U;   // 28 * 40ms = 1120ms

CHD44780::CHD44780(HD44780_TYPE type, unsigned int rows, unsigned int cols, const std::vector<unsigned int>& pins, unsigned int i2cAddress, bool pwm, unsigned int pwmPin, unsigned int pwmBright, unsigned int pwmDim, bool displayClock, bool utc, const std::string& dateFormat, const std::string& timeFormat) :
CDisplay(),
m_type(type),
m_callsign(),
m_id(0U),
m_duplex(false),
m_rows(rows),
m_cols(cols),
m_rb(pins.size() == 6U ? pins.at(0U) : 0U),
m_strb(pins.size() == 6U ? pins.at(1U) : 0U),
m_d0(pins.size() == 6U ? pins.at(2U) : 0U),
m_d1(pins.size() == 6U ? pins.at(3U) : 0U),
m_d2(pins.size() == 6U ? pins.at(4U) : 0U),
m_d3(pins.size() == 6U ? pins.at(5U) : 0U),
m_i2cAddress(i2cAddress),
m_pwm(pwm),
m_pwmPin(pwmPin),
m_pwmBright(pwmBright),
m_pwmDim(pwmDim),
m_displayClock(displayClock),
m_utc(utc),
m_dateFormat(dateFormat),
m_timeFormat(timeFormat),
m_fd(-1),
m_dmr(false),
m_clockDisplayTimer(1000U, 0U, 250U),   // Update the clock display every 250ms
m_rssiCount1(0U), 
m_rssiCount2(0U)
{
	assert(rows > 1U);
	assert(cols > 15U);
}

// Text-based custom character for "from"
static unsigned char fmChar[8] =
{
	0x1C,	// ###..
	0x10,	// #....
	0x18,	// ##...
	0x10,	// #....
	0x05,	// ..#.#
	0x07,	// ..###
	0x05,	// ..#.#
	0x05	// ..#.#
};

// Text-based custom character for "to"
static unsigned char toChar[8] =
{
	0x1C,	// ###..
	0x08,	// .#...
	0x08,	// .#...
	0x08,	// .#...
	0x02,	// ...#.
	0x05,	// ..#.#
	0x05,	// ..#.#
	0x02	// ...#.
};

// Icon-based custom character for RF traffic
static unsigned char rfChar[8] =
{
	0x1F,	// #####
	0x15,	// #.#.#
	0x0E,	// .###.
	0x04,	// ..#..
	0x04,	// ..#..
	0x04,	// ..#..
	0x04,	// ..#..
	0x00	// .....
};

// Icon-based custom character for network traffic
static unsigned char ipChar[8] =
{
	0x00,	// .....
	0x0E,	// .###.
	0x11,	// #...#
	0x04,	// ..#..
	0x0A,	// .#.#.
	0x00,	// .....
	0x04,	// ..#..
	0x00	// .....
};

// Icon-based custom character for call to talkgroup
static unsigned char tgChar[8] =
{
	0x0E,	// .###.
	0x11,	// #...#
	0x11,	// #...#
	0x11,	// #...#
	0x0A,	// .#.#.
	0x0C,	// .##..
	0x10,	// #....
	0x00	// .....
};

// Icon-based custom character for private call
static unsigned char privChar[8] =
{
	0x04,	// ..#..
	0x00,	// .....
	0x1F,	// #####
	0x0E,	// .###.
	0x0E,	// .###.
	0x0A,	// .#.#.
	0x0A,	// .#.#.
	0x00	// .....
};

CHD44780::~CHD44780()
{
}

bool CHD44780::open()
{
	::wiringPiSetup();

	if (m_pwm) {
		if (m_pwmPin != 1U) {
			::softPwmCreate(m_pwmPin, 0, 100);
			::softPwmWrite(m_pwmPin, m_pwmDim);
		} else {
			::pinMode(m_pwmPin, PWM_OUTPUT);
			::pwmWrite(m_pwmPin, (m_pwmDim / 100) * 1024);
		}
	}

	switch (m_type) {
		case HD44780_TYPE::ADAFRUIT:
			adafruitLCDSetup();
			break;
		case HD44780_TYPE::PCF8574:
			pcf8574LCDSetup();
			break;
		default:
			break;
	}

	m_fd = ::lcdInit(m_rows, m_cols, 4, m_rb, m_strb, m_d0, m_d1, m_d2, m_d3, 0, 0, 0, 0);
	if (m_fd == -1) {
		LogError("Unable to open the HD44780");
		return false;
	}
	
	::lcdDisplay(m_fd, 1);
	::lcdCursor(m_fd, 0);
	::lcdCursorBlink(m_fd, 0);
	::lcdCharDef(m_fd, 0, fmChar);
	::lcdCharDef(m_fd, 1, toChar);
	::lcdCharDef(m_fd, 2, rfChar);
	::lcdCharDef(m_fd, 3, ipChar);
	::lcdCharDef(m_fd, 4, privChar);
	::lcdCharDef(m_fd, 5, tgChar);

	return true;
}

void CHD44780::adafruitLCDSetup()
{
    // The other control pins are initialised with lcdInit()
    ::mcp23017Setup(AF_BASE, m_i2cAddress);

    // Backlight LEDs    
    ::pinMode(AF_RED,   OUTPUT);
    ::pinMode(AF_GREEN, OUTPUT);
    ::pinMode(AF_BLUE,  OUTPUT);

    // Control signals
    ::pinMode(AF_RW, OUTPUT);
    ::digitalWrite(AF_RW, LOW);

	m_rb   = AF_RS;
	m_strb = AF_E;
	m_d0   = AF_D0;
	m_d1   = AF_D1;
	m_d2   = AF_D2;
	m_d3   = AF_D3;
}

void CHD44780::adafruitLCDColour(ADAFRUIT_COLOUR colour)
{
	// Only the Adafruit plate has the RGB backlight
	if (m_type != HD44780_TYPE::ADAFRUIT)
		return;

	switch (colour) {
		 case ADAFRUIT_COLOUR::OFF:
		 		::digitalWrite(AF_RED, AF_OFF);
		 		::digitalWrite(AF_GREEN, AF_OFF);
		 		::digitalWrite(AF_BLUE, AF_OFF);
		 		break;
		 case ADAFRUIT_COLOUR::WHITE:
		 		::digitalWrite(AF_RED, AF_ON);
		 		::digitalWrite(AF_GREEN, AF_ON);
		 		::digitalWrite(AF_BLUE, AF_ON);
		 		break;
		 case ADAFRUIT_COLOUR::RED:
		 		::digitalWrite(AF_RED, AF_ON);
		 		::digitalWrite(AF_GREEN, AF_OFF);
		 		::digitalWrite(AF_BLUE, AF_OFF);
		 		break;
		 case ADAFRUIT_COLOUR::GREEN:
		 		::digitalWrite(AF_RED, AF_OFF);
		 		::digitalWrite(AF_GREEN, AF_ON);
		 		::digitalWrite(AF_BLUE, AF_OFF);
		 		break;
		 case ADAFRUIT_COLOUR::BLUE:
		 		::digitalWrite(AF_RED, AF_OFF);
		 		::digitalWrite(AF_GREEN, AF_OFF);
		 		::digitalWrite(AF_BLUE, AF_ON);
		 		break;
		 case ADAFRUIT_COLOUR::PURPLE:
		 		::digitalWrite(AF_RED, AF_ON);
		 		::digitalWrite(AF_GREEN, AF_OFF);
		 		::digitalWrite(AF_BLUE, AF_ON);
		 		break;
		 case ADAFRUIT_COLOUR::YELLOW:
		 		::digitalWrite(AF_RED, AF_ON);
		 		::digitalWrite(AF_GREEN, AF_ON);
		 		::digitalWrite(AF_BLUE, AF_OFF);
		 		break;
		 case ADAFRUIT_COLOUR::ICE:
		 		::digitalWrite(AF_RED, AF_OFF);
		 		::digitalWrite(AF_GREEN, AF_ON);
		 		::digitalWrite(AF_BLUE, AF_ON);
		 		break;
		 default:
		 	break;
	}
}

void CHD44780::pcf8574LCDSetup()
{
	// Initalize PFC8574
	::pcf8574Setup(AF_BASE, m_i2cAddress);

	// Turn on backlight
	::pinMode(PCF_BL, OUTPUT);
	::digitalWrite(PCF_BL, 1);

	// Set LCD to write mode.
	::pinMode(PCF_RW, OUTPUT);
	::digitalWrite(PCF_RW, 0);

	m_rb   = PCF_RS;
	m_strb = PCF_E;
	m_d0   = PCF_D0;
	m_d1   = PCF_D1;
	m_d2   = PCF_D2;
	m_d3   = PCF_D3;
}

void CHD44780::setIdleInt()
{
	m_clockDisplayTimer.start();          // Start the clock display in IDLE only
	::lcdClear(m_fd);
	
	adafruitLCDColour(ADAFRUIT_COLOUR::WHITE);
	if (m_pwm) {
		if (m_pwmPin != 1U)
			::softPwmWrite(m_pwmPin, m_pwmDim);
		else
			::pwmWrite(m_pwmPin, (m_pwmDim / 100) * 1024);
	}

	// Print callsign and ID at on top row for all screen sizes
	::lcdPosition(m_fd, 0, 0);
	::lcdPrintf(m_fd, "%-6s", m_callsign.c_str());
	::lcdPosition(m_fd, m_cols - 7, 0);
	if (m_id != 0U)
		::lcdPrintf(m_fd, "%7u", m_id);
	else
		::lcdPuts(m_fd, "       ");

	// Print MMDVM and Idle on bottom row for all screen sizes
	::lcdPosition(m_fd, 0, m_rows - 1);
	::lcdPuts(m_fd, "MMDVM");
	::lcdPosition(m_fd, m_cols - 4, m_rows - 1);
	::lcdPuts(m_fd, "Idle");              // Gets overwritten by clock on 2 line screen

	m_dmr = false;
}

void CHD44780::setErrorInt()
{
	adafruitLCDColour(ADAFRUIT_COLOUR::RED);
	m_clockDisplayTimer.stop();           // Stop the clock display
	::lcdClear(m_fd);

	if (m_pwm) {
		if (m_pwmPin != 1U)
			::softPwmWrite(m_pwmPin, m_pwmBright);
		else
			::pwmWrite(m_pwmPin, (m_pwmBright / 100) * 1024);
	}

	::lcdPosition(m_fd, 0, 0);
	::lcdPuts(m_fd, "MMDVM");

	::lcdPosition(m_fd, 0, 1);
	::lcdPrintf(m_fd, "ERROR");

	m_dmr = false;
}

void CHD44780::setLockoutInt()
{
	adafruitLCDColour(ADAFRUIT_COLOUR::RED);
	m_clockDisplayTimer.stop();           // Stop the clock display
	::lcdClear(m_fd);

	if (m_pwm) {
		if (m_pwmPin != 1U)
			::softPwmWrite(m_pwmPin, m_pwmBright);
		else
			::pwmWrite(m_pwmPin, (m_pwmBright / 100) * 1024);
	}

	::lcdPosition(m_fd, 0, 0);
	::lcdPuts(m_fd, "MMDVM");

	::lcdPosition(m_fd, 0, 1);
	::lcdPuts(m_fd, "Lockout");

	m_dmr = false;
}

void CHD44780::setQuitInt()
{
	adafruitLCDColour(ADAFRUIT_COLOUR::RED);
	m_clockDisplayTimer.stop();           // Stop the clock display
	::lcdClear(m_fd);

	if (m_pwm) {
		if (m_pwmPin != 1U)
			::softPwmWrite(m_pwmPin, m_pwmBright);
		else
			::pwmWrite(m_pwmPin, (m_pwmBright / 100) * 1024);
	}

	::lcdPosition(m_fd, 0, 0);
	::lcdPuts(m_fd, "MMDVM");

	::lcdPosition(m_fd, 0, 1);
	::lcdPuts(m_fd, "STOPPED");

	m_dmr = false;
}

void CHD44780::writeDStarInt(const std::string& my1, const std::string& my2, const std::string& your, const std::string& type, const std::string& reflector)
{
	adafruitLCDColour(ADAFRUIT_COLOUR::RED);
	m_clockDisplayTimer.stop();           // Stop the clock display
	::lcdClear(m_fd);

	if (m_pwm) {
		if (m_pwmPin != 1U)
			::softPwmWrite(m_pwmPin, m_pwmBright);
		else
			::pwmWrite(m_pwmPin, (m_pwmBright / 100) * 1024);
	}

	if (m_rows > 2U) {
		::lcdPosition(m_fd, 0, (m_rows / 2) - 2);
		::snprintf(m_buffer1, sizeof(m_buffer1), "%s%s", "D-Star", DEADSPACE.c_str());
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	}

	::lcdPosition(m_fd, 0, (m_rows / 2) - 1);
	::lcdPutchar(m_fd, 0);
	::lcdPrintf(m_fd, " %.8s/%.4s", my1.c_str(), my2.c_str());
	::lcdPosition(m_fd, m_cols - 1, (m_rows / 2) - 1);

	if (type == "R")
		::lcdPutchar(m_fd, 2);
	else
		::lcdPutchar(m_fd, 3);

	::snprintf(m_buffer1, sizeof(m_buffer1), "%.8s", your.c_str());
	
	char *p = m_buffer1;
	for (; *p; ++p) {
		if (*p == ' ')
			*p = '_';
	}

	if (reflector != "        ") {
		if (m_rows == 2 && m_cols == 40) {
			::snprintf(m_buffer3, sizeof(m_buffer3), " via %.8s", reflector.c_str());
			::strcat(m_buffer1, m_buffer3);
		} else if (m_rows > 2) {
			::snprintf(m_buffer3, sizeof(m_buffer3), "via %.8s", reflector.c_str());
			::lcdPosition(m_fd, 0, (m_rows / 2) + 1);
			::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer3);
		}
	}

	::lcdPosition(m_fd, 0, (m_rows / 2));
	::lcdPutchar(m_fd, 1);
	::lcdPrintf(m_fd, " %.*s", m_cols, m_buffer1);

	m_dmr = false;
	m_rssiCount1 = 0U; 
} 
 
void CHD44780::writeDStarRSSIInt(int rssi)
{
	if (m_rssiCount1 == 0U && m_rows > 2) {
		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%3ddBm", rssi);
	}

	m_rssiCount1++;
	if (m_rssiCount1 >= DSTAR_RSSI_COUNT)
		m_rssiCount1 = 0U;
}

void CHD44780::clearDStarInt()
{
	adafruitLCDColour(ADAFRUIT_COLOUR::PURPLE);
	m_clockDisplayTimer.stop();           // Stop the clock display
	::lcdClear(m_fd);

	::lcdPosition(m_fd, 0, (m_rows / 2) - 1);
	::snprintf(m_buffer2, sizeof(m_buffer2), "%s%s", "D-Star", DEADSPACE.c_str());
	::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer2);
	::lcdPosition(m_fd, 0, (m_rows / 2));
	::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
}

void CHD44780::writeDMRInt(unsigned int slotNo, const std::string& src, bool group, unsigned int dst, const std::string& type)
{
	if (!m_dmr) {
		m_clockDisplayTimer.stop();          // Stop the clock display
		::lcdClear(m_fd);

		adafruitLCDColour(ADAFRUIT_COLOUR::GREEN);
		if (m_pwm) {
			if (m_pwmPin != 1U)
				::softPwmWrite(m_pwmPin, m_pwmBright);
			else
				::pwmWrite(m_pwmPin, (m_pwmBright / 100) * 1024);
		}

		if (m_duplex) {
			if (m_rows > 2U) {
				::lcdPosition(m_fd, 0, (m_rows / 2) - 2);
				::snprintf(m_buffer1, sizeof(m_buffer1), "%s%s", "DMR", DEADSPACE.c_str());
				::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
			}

			if (slotNo == 1U) {
				//m_dmrScrollTimer2.stop();
				::lcdPosition(m_fd, 0, (m_rows / 2));
				::lcdPrintf(m_fd, "2 %.*s", m_cols - 2U, LISTENING);
			} else {
				//m_dmrScrollTimer1.stop();
				::lcdPosition(m_fd, 0, (m_rows / 2) - 1);
				::lcdPrintf(m_fd, "1 %.*s", m_cols - 2U, LISTENING);
			}
		} else {
			//m_dmrScrollTimer2.stop();

			if (m_rows > 2U) {
				::lcdPosition(m_fd, 0, (m_rows / 2) - 2);
				::snprintf(m_buffer1, sizeof(m_buffer1), "%s", DEADSPACE.c_str());
				::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
			}

			::lcdPosition(m_fd, 0, (m_rows / 2) - 1);
			::snprintf(m_buffer1, sizeof(m_buffer1), "%s%s", "DMR", DEADSPACE.c_str());
			::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
			::lcdPosition(m_fd, 0, (m_rows / 2));
			::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
		}
	}

	adafruitLCDColour(ADAFRUIT_COLOUR::RED);
	if (m_duplex) {
		if (m_rows > 2U) {
			::lcdPosition(m_fd, 0, (m_rows / 2) - 2);
			::snprintf(m_buffer1, sizeof(m_buffer1), "%s%s", "DMR", DEADSPACE.c_str());
			::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
		}

		if (slotNo == 1U) {
			::lcdPosition(m_fd, 0, (m_rows / 2) - 1);
			::lcdPuts(m_fd, "1 ");
			if (m_cols > 16U)
				::snprintf(m_buffer1, sizeof(m_buffer1), "%s > %s%u%s", src.c_str(), group ? "TG" : "", dst, DEADSPACE.c_str());
			else
				::snprintf(m_buffer1, sizeof(m_buffer1), "%s>%u%s", src.c_str(), dst, DEADSPACE.c_str());
			::lcdPrintf(m_fd, "%.*s", m_cols - 2U, m_buffer1);

			::lcdPosition(m_fd, m_cols - 3U, (m_rows / 2) - 1);
			::lcdPuts(m_fd, " ");

			if (group)
				::lcdPutchar(m_fd, 5);
			else
				::lcdPutchar(m_fd, 4);

			if (type == "R")
				::lcdPutchar(m_fd, 2);
			else
				::lcdPutchar(m_fd, 3);
		} else {
			::lcdPosition(m_fd, 0, (m_rows / 2));
			::lcdPuts(m_fd, "2 ");

			if (m_cols > 16)
				::snprintf(m_buffer2, sizeof(m_buffer2), "%s > %s%u%s", src.c_str(), group ? "TG" : "", dst, DEADSPACE.c_str());
			else
				::snprintf(m_buffer2, sizeof(m_buffer2), "%s>%u%s", src.c_str(), dst, DEADSPACE.c_str());
			::lcdPrintf(m_fd, "%.*s", m_cols - 2U, m_buffer2);

			::lcdPosition(m_fd, m_cols - 3U, (m_rows / 2));
			::lcdPuts(m_fd, " ");

			if (group)
				::lcdPutchar(m_fd, 5);
			else
				::lcdPutchar(m_fd, 4);

			if (type == "R")
				::lcdPutchar(m_fd, 2);
			else
				::lcdPutchar(m_fd, 3);
		}
	} else {
		if (m_rows > 2U) {
			::lcdPosition(m_fd, 0, (m_rows / 2) - 2);
			::snprintf(m_buffer1, sizeof(m_buffer1), "%s%s", "DMR", DEADSPACE.c_str());
			::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
		}

		::lcdPosition(m_fd, 0, (m_rows / 2) - 1);
		::lcdPutchar(m_fd, 0);
		::snprintf(m_buffer2, sizeof(m_buffer2), " %s%s", src.c_str(), DEADSPACE.c_str());
		::lcdPrintf(m_fd, "%.*s", m_cols - 4U, m_buffer2);
		::lcdPosition(m_fd, m_cols - 1U, (m_rows / 2) - 1);

		if (type == "R")
			::lcdPutchar(m_fd, 2);
		else
			::lcdPutchar(m_fd, 3);

		::lcdPosition(m_fd, 0, (m_rows / 2));
		::lcdPutchar(m_fd, 1);
		::snprintf(m_buffer2, sizeof(m_buffer2), " %s%u%s", group ? "TG" : "", dst, DEADSPACE.c_str());
		::lcdPrintf(m_fd, "%.*s", m_cols - 4U, m_buffer2);
		::lcdPosition(m_fd, m_cols - 1U, (m_rows / 2));

		if (group)
			::lcdPutchar(m_fd, 5);
		else
			::lcdPutchar(m_fd, 4);
	}

	m_dmr = true;
	m_rssiCount1 = 0U; 
	m_rssiCount2 = 0U; 
} 
 
void CHD44780::writeDMRRSSIInt(unsigned int slotNo, int rssi)
{
	if (m_rows > 2) {
		if (slotNo == 1U) {
			if (m_rssiCount1 == 0U) {
				::lcdPosition(m_fd, 0, 3);
				::lcdPrintf(m_fd, "%3ddBm", rssi);
			}

			m_rssiCount1++;
			if (m_rssiCount1 >= DMR_RSSI_COUNT)
				m_rssiCount1 = 0U;
		} else {
			if (m_rssiCount2 == 0U) {
				::lcdPosition(m_fd, (m_cols / 2), 3);
				::lcdPrintf(m_fd, "%3ddBm", rssi);
			}

			m_rssiCount2++;
			if (m_rssiCount2 >= DMR_RSSI_COUNT)
				m_rssiCount2 = 0U;
		}
	}
}

void CHD44780::clearDMRInt(unsigned int slotNo)
{
	adafruitLCDColour(ADAFRUIT_COLOUR::PURPLE);
	m_clockDisplayTimer.stop();           // Stop the clock display

	if (m_duplex) {
		if (slotNo == 1U) {
			::lcdPosition(m_fd, 0, (m_rows / 2) - 1);
			::lcdPrintf(m_fd, "1 %.*s", m_cols - 2U, LISTENING);

			if (m_rows > 2) { // clear slot 1 RSSI
				::lcdPosition(m_fd, 0, 3);
				::lcdPrintf(m_fd, "%.*s", m_cols / 2, DEADSPACE.c_str());
			}
		} else {
			::lcdPosition(m_fd, 0, (m_rows / 2));
			::lcdPrintf(m_fd, "2 %.*s", m_cols - 2U, LISTENING);

			if (m_rows > 2) { // cleat slot 2 RSSI
				::lcdPosition(m_fd, m_cols / 2, 3);
				::lcdPrintf(m_fd, "%.*s", m_cols / 2, DEADSPACE.c_str());
			}
		}
	} else {
		if (m_rows > 2U) {
			::lcdPosition(m_fd, 0, (m_rows / 2) - 2);
			::snprintf(m_buffer1, sizeof(m_buffer1), "%s", DEADSPACE.c_str());
			::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
		}

		::lcdPosition(m_fd, 0, (m_rows / 2) - 1);
		::snprintf(m_buffer2, sizeof(m_buffer2), "%s%s", "DMR", DEADSPACE.c_str());
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer2);
		::lcdPosition(m_fd, 0, (m_rows / 2));
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	}
}

void CHD44780::writeFusionInt(const std::string& source, const std::string& /*dest*/, unsigned char dgid, const std::string& /*type*/, const std::string& /*origin*/)
{
	adafruitLCDColour(ADAFRUIT_COLOUR::RED);
	m_clockDisplayTimer.stop();           // Stop the clock display
	::lcdClear(m_fd);

	if (m_pwm) {
		if (m_pwmPin != 1U)
			::softPwmWrite(m_pwmPin, m_pwmBright);
		else
			::pwmWrite(m_pwmPin, (m_pwmBright / 100) * 1024);
	}

	::lcdPosition(m_fd, 0, 0);
	::lcdPuts(m_fd, "System Fusion");

	if (m_rows == 2U && m_cols == 16U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s >", source.c_str());
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	} else if (m_rows == 4U && m_cols == 16U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s >", source.c_str());
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);

		::snprintf(m_buffer1, sizeof(m_buffer1), "DG-ID %u", dgid);
		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	} else if (m_rows == 4U && m_cols == 20U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s >", source.c_str());
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);

		::snprintf(m_buffer1, sizeof(m_buffer1), "DG-ID %u", dgid);
		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	} else if (m_rows == 2 && m_cols == 40U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s > DG-ID %u", source.c_str(), dgid);

		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	}

	m_dmr = false;
	m_rssiCount1 = 0U; 
} 
 
void CHD44780::writeFusionRSSIInt(int rssi)
{
	if (m_rssiCount1 == 0U && m_rows > 2) {
		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%3ddBm", rssi);
	}

	m_rssiCount1++;
	if (m_rssiCount1 >= YSF_RSSI_COUNT)
		m_rssiCount1 = 0U;
}

void CHD44780::clearFusionInt()
{
	adafruitLCDColour(ADAFRUIT_COLOUR::PURPLE);
	m_clockDisplayTimer.stop();           // Stop the clock display

	if (m_rows == 2U && m_cols == 16U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	} else if (m_rows == 4U && m_cols == 16U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);

		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");

		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");
	} else if (m_rows == 4U && m_cols == 20U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);

		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");

		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");
	} else if (m_rows == 2 && m_cols == 40U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	}
}

void CHD44780::writeP25Int(const std::string& source, bool group, unsigned int dest, const std::string& /*type*/)
{
	adafruitLCDColour(ADAFRUIT_COLOUR::RED);
	m_clockDisplayTimer.stop();           // Stop the clock display
	::lcdClear(m_fd);

	if (m_pwm) {
		if (m_pwmPin != 1U)
			::softPwmWrite(m_pwmPin, m_pwmBright);
		else
			::pwmWrite(m_pwmPin, (m_pwmBright / 100) * 1024);
	}

	::lcdPosition(m_fd, 0, 0);
	::lcdPuts(m_fd, "P25");

	if (m_rows == 2U && m_cols == 16U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s >", source.c_str());
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	} else if (m_rows == 4U && m_cols == 16U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s >", source.c_str());
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);

		::snprintf(m_buffer1, sizeof(m_buffer1), "%s%u", group ? "TG" : "", dest);
		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	} else if (m_rows == 4U && m_cols == 20U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s >", source.c_str());
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);

		::snprintf(m_buffer1, sizeof(m_buffer1), "%s%u", group ? "TG" : "", dest);
		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	} else if (m_rows == 2 && m_cols == 40U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s > %s%u", source.c_str(), group ? "TG" : "", dest);

		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	}

	m_dmr = false;
	m_rssiCount1 = 0U; 
} 
 
void CHD44780::writeP25RSSIInt(int rssi)
{
	if (m_rssiCount1 == 0U && m_rows > 2) {
		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%3ddBm", rssi);
	}

	m_rssiCount1++;
	if (m_rssiCount1 >= P25_RSSI_COUNT)
		m_rssiCount1 = 0U;
}

void CHD44780::clearP25Int()
{
	adafruitLCDColour(ADAFRUIT_COLOUR::PURPLE);
	m_clockDisplayTimer.stop();           // Stop the clock display

	if (m_rows == 2U && m_cols == 16U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	} else if (m_rows == 4U && m_cols == 16U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);

		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");

		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");
	} else if (m_rows == 4U && m_cols == 20U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);

		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");

		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");
	} else if (m_rows == 2 && m_cols == 40U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	}
}

void CHD44780::writeNXDNInt(const std::string& source, bool group, unsigned int dest, const std::string& /*type*/)
{
	adafruitLCDColour(ADAFRUIT_COLOUR::RED);

	m_clockDisplayTimer.stop();           // Stop the clock display
	::lcdClear(m_fd);

	if (m_pwm) {
		if (m_pwmPin != 1U)
			::softPwmWrite(m_pwmPin, m_pwmBright);
		else
			::pwmWrite(m_pwmPin, (m_pwmBright / 100) * 1024);
	}

	::lcdPosition(m_fd, 0, 0);
	::lcdPuts(m_fd, "NXDN");

	if (m_rows == 2U && m_cols == 16U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s >", source.c_str());
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	} else if (m_rows == 4U && m_cols == 16U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s >", source.c_str());
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);

		::snprintf(m_buffer1, sizeof(m_buffer1), "%s%u", group ? "TG" : "", dest);
		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	} else if (m_rows == 4U && m_cols == 20U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s >", source.c_str());
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);

		::snprintf(m_buffer1, sizeof(m_buffer1), "%s%u", group ? "TG" : "", dest);
		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	} else if (m_rows == 2 && m_cols == 40U) {
		::snprintf(m_buffer1, sizeof(m_buffer1), "%.10s > %s%u", source.c_str(), group ? "TG" : "", dest);
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, m_buffer1);
	}

	m_dmr = false;
	m_rssiCount1 = 0U; 
} 
 
void CHD44780::writeNXDNRSSIInt(int rssi)
{
	if (m_rssiCount1 == 0U && m_rows > 2) {
		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%3ddBm", rssi);
	}

	m_rssiCount1++;
	if (m_rssiCount1 >= NXDN_RSSI_COUNT)
		m_rssiCount1 = 0U;
}

void CHD44780::clearNXDNInt()
{
	adafruitLCDColour(ADAFRUIT_COLOUR::PURPLE);
	m_clockDisplayTimer.stop();           // Stop the clock display

	if (m_rows == 2U && m_cols == 16U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	} else if (m_rows == 4U && m_cols == 16U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);

		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");

		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");
	} else if (m_rows == 4U && m_cols == 20U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);

		::lcdPosition(m_fd, 0, 2);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");

		::lcdPosition(m_fd, 0, 3);
		::lcdPrintf(m_fd, "%.*s", m_cols, "                    ");
	} else if (m_rows == 2 && m_cols == 40U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	}
}

void CHD44780::writeFMInt(const std::string& state)
{
	m_clockDisplayTimer.stop();           // Stop the clock display

	::lcdPosition(m_fd, 0, 0);
	::lcdPuts(m_fd, "FM");

	if (m_rows == 2U && m_cols == 16U) {
		::lcdPosition(m_fd, 3, 0);
		::lcdPrintf(m_fd, "%.*s", m_cols - 3, state.c_str());
	} else if (m_rows == 4U && m_cols == 16U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, state.c_str());
	} else if (m_rows == 4U && m_cols == 20U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, state.c_str());
	} else if (m_rows == 2 && m_cols == 40U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, state.c_str());
	}

	m_dmr = false;
}

void CHD44780::clearFMInt()
{
	m_clockDisplayTimer.stop();           // Stop the clock display

	if (m_rows == 2U && m_cols == 16U) {
		::lcdPosition(m_fd, 3, 0);
		::lcdPrintf(m_fd, "%.*s", m_cols - 3, LISTENING);
	} else if (m_rows == 4U && m_cols == 16U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	} else if (m_rows == 4U && m_cols == 20U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	} else if (m_rows == 2 && m_cols == 40U) {
		::lcdPosition(m_fd, 0, 1);
		::lcdPrintf(m_fd, "%.*s", m_cols, LISTENING);
	}
}

void CHD44780::writePOCSAGInt(uint32_t /*ric*/, const std::string& /*message*/)
{
	::lcdPosition(m_fd, m_cols - 5, m_rows - 1);
	::lcdPuts(m_fd, "POCSG");                 //  Shortened "POCSAG TX" to 5 characters because it wraps around onto the next line (or on 16x2 displays the 1st line).
}

void CHD44780::clearPOCSAGInt()
{
	::lcdPosition(m_fd, m_cols - 5, m_rows - 1);
	::lcdPuts(m_fd, " Idle");                 //  Reverted back to 5 character implementation.
}

void CHD44780::writeCWInt()
{
	::lcdPosition(m_fd, m_cols - 5, m_rows - 1);
	::lcdPuts(m_fd, "CW TX");
}

void CHD44780::clearCWInt()
{
	::lcdPosition(m_fd, m_cols - 5, m_rows - 1);
	::lcdPuts(m_fd, " Idle");
}

void CHD44780::writeGeneralInt(const std::string& callsign, unsigned int id, bool duplex)
{
	bool changed = (callsign != m_callsign) || (id != m_id);

	m_callsign = callsign;
	m_id       = id;
	m_duplex   = duplex;

	// The clock only runs while idle
	if (changed && m_clockDisplayTimer.isRunning())
		setIdleInt();
}

void CHD44780::clockInt(unsigned int ms)
{
	m_clockDisplayTimer.clock(ms);

	// Idle clock display 
	if (m_displayClock && m_clockDisplayTimer.isRunning() && m_clockDisplayTimer.hasExpired()) {
		time_t currentTime;
		struct tm *Time;
		::time(&currentTime);

		if (m_utc)
			Time = ::gmtime(&currentTime);
		else
			Time = ::localtime(&currentTime);
			
		setlocale(LC_TIME,"");
		CUtils::formatTime(m_buffer1, sizeof(m_buffer1), m_timeFormat, Time);  // Time
		CUtils::formatTime(m_buffer2, sizeof(m_buffer2), m_dateFormat, Time);  // Date

		if (m_cols == 16U && m_rows == 2U) {
			::lcdPosition(m_fd, m_cols - 10, 1);
			::lcdPrintf(m_fd, "%s%.*s", strlen(m_buffer1) > 8 ? "" : "  ", 10, m_buffer1);
		} else {
			::lcdPosition(m_fd, (m_cols - (strlen(m_buffer1) == 8 ? 8 : 10)) / 2, m_rows == 2 ? 1 : 2);
			::lcdPrintf(m_fd, "%.*s", strlen(m_buffer1) == 8 ? 8 : 10, m_buffer1);
			::lcdPosition(m_fd, (m_cols - strlen(m_buffer2)) / 2, m_rows == 2 ? 0 : 1);
			::lcdPrintf(m_fd, "%s", m_buffer2);
		}

		m_clockDisplayTimer.start();
	}
}

void CHD44780::close()
{
}

#endif

