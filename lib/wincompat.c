/* ----------------------------------------------------------------------------
   libconfig - A library for processing structured configuration files
   Copyright (C) 2005-2026  Mark A Lindner

   This file is part of libconfig.

   This library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public License
   as published by the Free Software Foundation; either version 2.1 of
   the License, or (at your option) any later version.

   This library is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with this library; if not, see
   <http://www.gnu.org/licenses/>.
   ----------------------------------------------------------------------------
*/

#include "wincompat.h"

#ifdef LIBCONFIG_WINDOWS_OS

#include <errno.h>
#include <io.h>
#include <stdlib.h>

int posix_fsync(int fd)
{
  HANDLE h = (HANDLE)_get_osfhandle(fd);
  if(h == INVALID_HANDLE_VALUE)
  {
    errno = EBADF;
    return(-1);
  }

  if(!FlushFileBuffers(h))
  {
    DWORD err = GetLastError();
    switch(err)
    {
      case ERROR_ACCESS_DENIED:
        return(0);

      case ERROR_INVALID_HANDLE:
        errno = EINVAL;
        break;

      default:
        errno = EIO;
    }
    return(-1);
  }

  return(0);
}

/* ------------------------------------------------------------------------- */

/* File names are UTF-8, as on other platforms, but fopen() takes names in
   the ANSI code page. Convert the name and mode and use _wfopen() instead.
   A name that is not valid UTF-8 is passed to fopen() unchanged. */

FILE *posix_fopen(const char *path, const char *mode)
{
  wchar_t *wpath, *wmode;
  int path_len, mode_len;
  FILE *stream = NULL;

  path_len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1,
                                 NULL, 0);
  mode_len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, mode, -1,
                                 NULL, 0);
  if((path_len <= 0) || (mode_len <= 0))
    return(fopen(path, mode));

  wpath = (wchar_t *)malloc(path_len * sizeof(wchar_t));
  wmode = (wchar_t *)malloc(mode_len * sizeof(wchar_t));
  if(!wpath || !wmode)
  {
    free(wpath);
    free(wmode);
    errno = ENOMEM;
    return(NULL);
  }

  if((MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wpath,
                          path_len) != 0)
     && (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, mode, -1, wmode,
                             mode_len) != 0))
    stream = _wfopen(wpath, wmode);
  else
    errno = EINVAL;

  free(wpath);
  free(wmode);
  return(stream);
}

#endif /* LIBCONFIG_WINDOWS_OS */
