/*
 *   Copyright (C) 2016,2017,2018,2020,2021,2023,2025,2026 by Jonathan Naylor G4KLX & Tony Corbett G0WFV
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

#if !defined(HD44780_H)
#define	HD44780_H

#if defined(USE_HD44780)

#include "Display.h"
#include "Timer.h"

#include <string>
#include <vector>

#include <mcp23017.h>
#include <pcf8574.h>

enum class ADAFRUIT_COLOUR {
	OFF,
	WHITE,
	RED,
	GREEN,
	BLUE,
	PURPLE,
	YELLOW,
	ICE
};

// How the HD44780 is connected: to the GPIO pins (4-bit), through the
// Adafruit i2c 16x2 RGB LCD Pi Plate (an MCP23017), or through a PCF8574
// 8-bit GPIO extender
enum class HD44780_TYPE {
	GPIO,
	ADAFRUIT,
	PCF8574
};

// The wiringPi pin base of the I2C GPIO extender
#define AF_BASE   100

// The Adafruit Pi LCD interface board's MCP23017 pins
/*   Not yet used defines (for possible future use)
 *
 *   #define AF_SELECT (AF_BASE +  0)
 *   #define AF_RIGHT  (AF_BASE +  1)
 *   #define AF_DOWN   (AF_BASE +  2)
 *   #define AF_UP     (AF_BASE +  3)
 *   #define AF_LEFT   (AF_BASE +  4)
 */

#define AF_RED    (AF_BASE +  6)
#define AF_GREEN  (AF_BASE +  7)
#define AF_BLUE   (AF_BASE +  8)

#define AF_D3     (AF_BASE +  9)
#define AF_D2     (AF_BASE + 10)
#define AF_D1     (AF_BASE + 11)
#define AF_D0     (AF_BASE + 12)
#define AF_E      (AF_BASE + 13)
#define AF_RW     (AF_BASE + 14)
#define AF_RS     (AF_BASE + 15)

#define AF_ON     LOW
#define AF_OFF    HIGH

// The PCF8574 GPIO extender's pins
#define PCF_RS    (AF_BASE +  0)
#define PCF_RW    (AF_BASE +  1)
#define PCF_E     (AF_BASE +  2)
#define PCF_BL    (AF_BASE +  3)
#define PCF_D0    (AF_BASE +  4)
#define PCF_D1    (AF_BASE +  5)
#define PCF_D2    (AF_BASE +  6)
#define PCF_D3    (AF_BASE +  7)

class CHD44780 : public CDisplay
{
public:
	CHD44780(HD44780_TYPE type, unsigned int rows, unsigned int cols, const std::vector<unsigned int>& pins, unsigned int i2cAddress, bool pwm, unsigned int pwmPin, unsigned int pwmBright, unsigned int pwmDim, bool displayClock, bool utc, const std::string& dateFormat, const std::string& timeFormat);
	virtual ~CHD44780();

	virtual bool open() override;

	virtual void close() override;

protected:
	virtual void setIdleInt() override;
	virtual void setErrorInt() override;
	virtual void setLockoutInt() override;
	virtual void setQuitInt() override;

	virtual void writeDStarInt(const std::string& my1, const std::string& my2, const std::string& your, const std::string& type, const std::string& reflector) override;
	virtual void writeDStarRSSIInt(int rssi) override;
	virtual void clearDStarInt() override;

	virtual void writeDMRInt(unsigned int slotNo, const std::string& src, bool group, unsigned int dst, const std::string& type) override;
	virtual void writeDMRRSSIInt(unsigned int slotNo, int rssi) override;
	virtual void clearDMRInt(unsigned int slotNo) override;

	virtual void writeFusionInt(const std::string& source, const std::string& dest, unsigned char dgid, const std::string& type, const std::string& origin) override;
	virtual void writeFusionRSSIInt(int rssi) override;
	virtual void clearFusionInt() override;

	virtual void writeP25Int(const std::string& source, bool group, unsigned int dest, const std::string& type) override;
	virtual void writeP25RSSIInt(int rssi) override;
	virtual void clearP25Int() override;

	virtual void writeNXDNInt(const std::string& source, bool group, unsigned int dest, const std::string& type) override;
	virtual void writeNXDNRSSIInt(int rssi) override;
	virtual void clearNXDNInt() override;

	virtual void writeFMInt(const std::string& state) override;
	virtual void clearFMInt() override;

	virtual void writePOCSAGInt(uint32_t ric, const std::string& message) override;
	virtual void clearPOCSAGInt() override;

	virtual void writeCWInt() override;
	virtual void clearCWInt() override;

	virtual void writeGeneralInt(const std::string& callsign, unsigned int id, bool duplex) override;

	virtual void clockInt(unsigned int ms) override;

private:
	HD44780_TYPE m_type;
	std::string  m_callsign;
	unsigned int m_id;
	bool         m_duplex;
	unsigned int m_rows;
	unsigned int m_cols;
	unsigned int m_rb;
	unsigned int m_strb;
	unsigned int m_d0;
	unsigned int m_d1;
	unsigned int m_d2;
	unsigned int m_d3;
	unsigned int m_i2cAddress;
	bool         m_pwm;
	unsigned int m_pwmPin;
	unsigned int m_pwmBright;
	unsigned int m_pwmDim;
	bool         m_displayClock;
	bool         m_utc;
	std::string  m_dateFormat;
	std::string  m_timeFormat;
	int          m_fd;
	bool         m_dmr;
	CTimer       m_clockDisplayTimer;
	unsigned int m_rssiCount1;
	unsigned int m_rssiCount2;
/*
	CTimer       m_dmrScrollTimer1;
	CTimer       m_dmrScrollTimer2;
	CTimer       m_dstarScrollTimer;
*/

	void adafruitLCDSetup();
	void adafruitLCDColour(ADAFRUIT_COLOUR colour);

	void pcf8574LCDSetup();
};

#endif

#endif
