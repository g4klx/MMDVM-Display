/*
 *   Copyright (C) 2015-2023,2025,2026 by Jonathan Naylor G4KLX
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

#if !defined(CONF_H)
#define	CONF_H

#include <string>
#include <vector>

class CConf
{
public:
	CConf(const std::string& file);
	~CConf();

	bool read();

	// The General section
	std::string  getDisplay() const;
	bool         getTemperatureInF() const;
	std::string  getDateFormat() const;
	std::string  getTimeFormat() const;
	bool         getDaemon() const;

	// The Log section
	unsigned int getLogMQTTLevel() const;
	unsigned int getLogDisplayLevel() const;

	// The MQTT section
	std::string    getMQTTAddress() const;
	unsigned short getMQTTPort() const;
	unsigned int   getMQTTKeepalive() const;
	std::string    getMQTTName() const;
	bool           getMQTTAuthEnabled() const;
	std::string    getMQTTUsername() const;
	std::string    getMQTTPassword() const;
	std::string    getMQTTHostName() const;
	std::string    getMQTTInfoName() const;
	std::string    getHostConfName() const;

	// The TFT Surenoo section
	std::string  getTFTSurenooPort() const;
	unsigned int getTFTSurenooBrightness() const;
	unsigned int getTFTSurenooScreenLayout() const;


	// The FrameBuffer section (any Linux framebuffer: HDMI, DSI, composite, fbtft, ...)
	std::string  getFrameBufferDevice() const;
	unsigned int getFrameBufferRotation() const;
	unsigned int getFrameBufferBrightness() const;
	unsigned int getFrameBufferIdleBrightness() const;
	unsigned int getFrameBufferIdleTimeout() const;
	std::string  getFrameBufferOverlayDir() const;
	std::string  getFrameBufferOverlay() const;
	std::string  getFrameBufferVT() const;

	// The HD44780 section
	std::string  getHD44780Type() const;
	unsigned int getHD44780Rows() const;
	unsigned int getHD44780Columns() const;
	std::vector<unsigned int> getHD44780Pins() const;
	unsigned int getHD44780i2cAddress() const;
	bool         getHD44780PWM() const;
	unsigned int getHD44780PWMPin() const;
	unsigned int getHD44780PWMBright() const;
	unsigned int getHD44780PWMDim() const;
	bool         getHD44780DisplayClock() const;
	bool         getHD44780UTC() const;

	// The Nextion section
	std::string  getNextionPort() const;
	unsigned int getNextionSpeed() const;
	unsigned int getNextionBrightness() const;
	bool         getNextionDisplayClock() const;
	bool         getNextionUTC() const;
	unsigned int getNextionIdleBrightness() const;
	unsigned int getNextionScreenLayout() const;
	std::string  getNextionGroupsFile() const;
	unsigned int getNextionSleepWhenIdle() const;
	std::string  getNextionDMRIdFile() const;
	std::string  getNextionNXDNIdFile() const;
	std::string  getFile() const;

	// The OLED section
	unsigned char  getOLEDType() const;
	unsigned char  getOLEDBrightness() const;
	bool           getOLEDInvert() const;
	bool           getOLEDScroll() const;
	bool           getOLEDRotate() const;
	bool           getOLEDLogoScreensaver() const;

	// The LCDproc section
	std::string  getLCDprocAddress() const;
	unsigned short getLCDprocPort() const;
	unsigned short getLCDprocLocalPort() const;
	bool         getLCDprocDisplayClock() const;
	bool         getLCDprocUTC() const;
	bool         getLCDprocDimOnIdle() const;

private:
	std::string  m_file;
	std::string  m_display;
	bool         m_temperatureInF;
	std::string  m_dateFormat;
	std::string  m_timeFormat;
	bool         m_daemon;

	unsigned int m_logMQTTLevel;
	unsigned int m_logDisplayLevel;

	std::string  m_mqttAddress;
	unsigned short m_mqttPort;
	unsigned int m_mqttKeepalive;
	std::string  m_mqttName;
	bool         m_mqttAuthEnabled;
	std::string  m_mqttUsername;
	std::string  m_mqttPassword;
	std::string  m_mqttHostName;
	std::string  m_mqttInfoName;
	std::string  m_hostConfName;

	std::string  m_tftSurenooPort;
	unsigned int m_tftSurenooBrightness;
	unsigned int m_tftSurenooScreenLayout;


	std::string  m_frameBufferDevice;
	unsigned int m_frameBufferRotation;
	unsigned int m_frameBufferBrightness;
	unsigned int m_frameBufferIdleBrightness;
	unsigned int m_frameBufferIdleTimeout;
	std::string  m_frameBufferOverlayDir;
	std::string  m_frameBufferOverlay;
	std::string  m_frameBufferVT;

	std::string  m_hd44780Type;
	unsigned int m_hd44780Rows;
	unsigned int m_hd44780Columns;
	std::vector<unsigned int> m_hd44780Pins;
	unsigned int m_hd44780i2cAddress;
	bool         m_hd44780PWM;
	unsigned int m_hd44780PWMPin;
	unsigned int m_hd44780PWMBright;
	unsigned int m_hd44780PWMDim;
	bool         m_hd44780DisplayClock;
	bool         m_hd44780UTC;

	std::string  m_nextionPort;
	unsigned int m_nextionSpeed;
	unsigned int m_nextionBrightness;
	bool         m_nextionDisplayClock;
	bool         m_nextionUTC;
	unsigned int m_nextionIdleBrightness;
	unsigned int m_nextionScreenLayout;
	std::string  m_nextionGroupsFile;
	unsigned int m_nextionSleepWhenIdle;
	std::string  m_nextionDMRIdFile;
	std::string  m_nextionNXDNIdFile;
  
	unsigned char m_oledType;
	unsigned char m_oledBrightness;
	bool          m_oledInvert;
	bool          m_oledScroll;
	bool          m_oledRotate;
	bool          m_oledLogoScreensaver;

	std::string  m_lcdprocAddress;
	unsigned short m_lcdprocPort;
	unsigned short m_lcdprocLocalPort;
	bool         m_lcdprocDisplayClock;
	bool         m_lcdprocUTC;
	bool         m_lcdprocDimOnIdle;
};

#endif
