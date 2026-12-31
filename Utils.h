/*
 *	Copyright (C) 2009,2014,2015,2023 by Jonathan Naylor, G4KLX
 *
 *	This program is free software; you can redistribute it and/or modify
 *	it under the terms of the GNU General Public License as published by
 *	the Free Software Foundation; version 2 of the License.
 *
 *	This program is distributed in the hope that it will be useful,
 *	but WITHOUT ANY WARRANTY; without even the implied warranty of
 *	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *	GNU General Public License for more details.
 */

#ifndef	Utils_H
#define	Utils_H

#include <string>
#include <cstddef>
#include <ctime>

class CUtils {
public:
	static void dump(const std::string& title, const unsigned char* data, unsigned int length);
	static void dump(int level, const std::string& title, const unsigned char* data, unsigned int length);

	static std::string createTimestamp();

	// Writes t into buffer (length bytes) in the strftime() format fmt, or
	// leaves it empty when the result does not fit
	static void formatTime(char* buffer, size_t length, const std::string& fmt, const struct tm* t);

private:
};

#endif
