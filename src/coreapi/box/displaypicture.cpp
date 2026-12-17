/*
 * displaypicture.cpp - the picture a front display writes to a file
 *
 * Copyright (C) 2026 NI-Team
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#include <config.h>

#include "coreapi/box/displaypicture.h"

#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

namespace coreapi
{

namespace
{

/* The file a copy is written to before it gets its name. It lies where
   others may write, such as /tmp, and this process writes as root: a link
   there is not followed, a named pipe is not waited on, and only a regular
   file that no other name shares is written over. */
FILE *openAside(const std::string &aside)
{
	const int fd = ::open(aside.c_str(), O_WRONLY | O_CREAT | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0666);
	if (fd < 0)
		return NULL;
	struct stat st;
	const int flags = ::fcntl(fd, F_GETFL);
	if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_nlink > 1
	    || flags == -1 || ::fcntl(fd, F_SETFL, flags & ~O_NONBLOCK) != 0
	    || ::ftruncate(fd, 0) != 0)
	{
		::close(fd);
		return NULL;
	}
	FILE *out = fdopen(fd, "wb");
	if (out == NULL)
		::close(fd);
	return out;
}

/* Written aside and renamed so that the name the server opens after the lock
   is given back only ever holds a whole file. The source is not made whole by
   this: LCD4Linux may rewrite it in place while it is read, which shows as a
   changed mtime or size, and then the copy is made once more. */
Status copyOnce(const char *from, const std::string &to, bool mayRetry, bool &again)
{
	again = false;
	FILE *in = fopen(from, "rb");
	if (in == NULL)
		return Status::NotSupported;
	struct stat before;
	const bool known = ::fstat(fileno(in), &before) == 0;
	const std::string aside = to + ".tmp";
	FILE *out = openAside(aside);
	if (out == NULL)
	{
		fclose(in);
		// what stood there goes, so the next copy can be written
		remove(aside.c_str());
		return Status::Internal;
	}
	char buf[4096];
	size_t n = 0;
	bool whole = true;
	while (whole && (n = fread(buf, 1, sizeof(buf), in)) > 0)
		whole = fwrite(buf, 1, n, out) == n;
	whole = whole && !ferror(in);
	struct stat after;
	again = mayRetry && known && ::fstat(fileno(in), &after) == 0
		&& (after.st_mtime != before.st_mtime || after.st_size != before.st_size);
	fclose(in);
	whole = (fclose(out) == 0) && whole;
	if (again)
	{
		remove(aside.c_str());
		return Status::Ok;
	}
	if (!whole || rename(aside.c_str(), to.c_str()) != 0)
	{
		remove(aside.c_str());
		return Status::Internal;
	}
	return Status::Ok;
}

} // namespace

bool displayPictureLive(const char *path, bool running)
{
	struct stat st;
	return running && ::stat(path, &st) == 0 && ::access(path, R_OK) == 0;
}

Status copyDisplayPicture(const char *from, const std::string &to)
{
	Status s = Status::Internal;
	for (int attempt = 0; attempt < 2; ++attempt)
	{
		bool again = false;
		s = copyOnce(from, to, attempt == 0, again);
		if (!again)
			break;
	}
	return s;
}

} // namespace coreapi
