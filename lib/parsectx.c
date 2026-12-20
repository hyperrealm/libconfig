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

#include "parsectx.h"

/* ------------------------------------------------------------------------- */

void libconfig_parsectx_append_string(struct parse_context *ctx,
				      const char *str,
				      int literal)
{
  if(ctx->string.length == 0)
    ctx->literal = literal;
  else if(!literal)
    ctx->literal = 0;

  libconfig_strbuf_append_string(&(ctx->string), str);
}

/* ------------------------------------------------------------------------- */
