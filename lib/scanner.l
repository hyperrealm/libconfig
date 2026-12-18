/* -*- mode: C -*- */
/* --------------------------------------------------------------------------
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

%option nounistd
%option never-interactive
%option reentrant
%option noyywrap
%option yylineno
%option nounput
%option bison-bridge
%option header-file="scanner.h"
%option outfile="lex.yy.c"
%option extra-type="struct scan_context *"
%option noyyalloc noyyrealloc

%{

#ifdef _MSC_VER
#pragma warning (disable: 4996)
#endif

#include <stdlib.h>
#include <errno.h>
#include <ctype.h>
#include <string.h>
#include <limits.h>

#include "parsectx.h"
#include "scanctx.h"
#include "grammar.h"
#include "wincompat.h"
#include "util.h"
static int libconfig_yyread(char *buf, int max_size, FILE *input);
#define YY_NO_INPUT /* Suppress generation of useless input() function */
#define YY_INPUT(buf, result, max_size) ((result) = libconfig_yyread((buf), (max_size), yyin))
%}

true              [Tt][Rr][Uu][Ee]
false             [Ff][Aa][Ll][Ss][Ee]
name              [A-Za-z\*][-A-Za-z0-9_\*]*
integer           [-+]?[0-9]+
integer64         [-+]?[0-9]+L(L)?
bin               0[bB]([01]){1,64}(L(L)?)?
oct               0[oOqQ]([0-7]){1,22}(L(L)?)?
hex               0[Xx]([0-9A-Fa-f]){1,16}(L(L)?)?
hexchar           \\[Xx][0-9A-Fa-f]{2}
timeinterval      ([0-9]+(d|h|m|s|ms|us|ns))+
float             ([-+]?([0-9]*)?\.[0-9]*([eE][-+]?[0-9]+)?)|([-+]?([0-9]+)(\.[0-9]*)?[eE][-+]?[0-9]+)
include_open ^[ \t]*@include[ \t]+\"

%x SINGLE_LINE_COMMENT MULTI_LINE_COMMENT STRING LITERAL_STRING INCLUDE

%%

(#|\/\/)                     { BEGIN SINGLE_LINE_COMMENT; }
<SINGLE_LINE_COMMENT>\n      { BEGIN INITIAL; }
<SINGLE_LINE_COMMENT>.       { /* ignore */ }

\/\*                         { BEGIN MULTI_LINE_COMMENT; }
<MULTI_LINE_COMMENT>\*\/     { BEGIN INITIAL; }
<MULTI_LINE_COMMENT>.        { /* ignore */ }
<MULTI_LINE_COMMENT>\n       { /* ignore */ }

\"                { BEGIN STRING; }
<STRING>[^\"\\]+  {
                    if(strlen(yytext) != (size_t)yyleng)
                    {
                      /* A NUL byte cannot be represented in the C-string
                         value, so the rest of the match would be dropped;
                         reject it, as the \x00 escape already is. */
                      yyextra->config->error_text =
                        "NUL byte is not allowed in strings";
                      yyextra->config->error_file =
                        libconfig_scanctx_current_filename(yyextra);
                      yyextra->config->error_line =
                        libconfig_yyget_lineno(yyscanner);
                      BEGIN INITIAL;
                      return(TOK_ERROR);
                    }
                    libconfig_scanctx_append_string(yyextra, yytext);
                  }
<STRING>\\a       { libconfig_scanctx_append_char(yyextra, '\a'); }
<STRING>\\b       { libconfig_scanctx_append_char(yyextra, '\b'); }
<STRING>\\n       { libconfig_scanctx_append_char(yyextra, '\n'); }
<STRING>\\r       { libconfig_scanctx_append_char(yyextra, '\r'); }
<STRING>\\t       { libconfig_scanctx_append_char(yyextra, '\t'); }
<STRING>\\v       { libconfig_scanctx_append_char(yyextra, '\v'); }
<STRING>\\f       { libconfig_scanctx_append_char(yyextra, '\f'); }
<STRING>\\\\      { libconfig_scanctx_append_char(yyextra, '\\'); }
<STRING>\\\"      { libconfig_scanctx_append_char(yyextra, '\"'); }
<STRING>{hexchar} {
                    char c = (char)(strtol(yytext + 2, NULL, 16) & 0xFF);
                    if(c == '\0')
                    {
                      /* A NUL byte cannot be represented in the
                         C-string value; reject it instead of silently
                         truncating the string at this point. */
                      yyextra->config->error_text =
                        "\\x00 is not allowed in strings";
                      yyextra->config->error_file =
                        libconfig_scanctx_current_filename(yyextra);
                      yyextra->config->error_line =
                        libconfig_yyget_lineno(yyscanner);
                      BEGIN INITIAL;
                      return(TOK_ERROR);
                    }
                    libconfig_scanctx_append_char(yyextra, c);
                  }
<STRING>\\        { libconfig_scanctx_append_char(yyextra, '\\'); }
<STRING>\"        {
                    yylval->sval = libconfig_scanctx_take_string(yyextra);
                    BEGIN INITIAL;
                    return(TOK_STRING);
                  }

\'                { BEGIN LITERAL_STRING; }
<LITERAL_STRING>[\n\r] {
                    libconfig_scanctx_discard_string(yyextra);
		    BEGIN INITIAL;
		    return(TOK_ERROR);
                  }
<LITERAL_STRING><<EOF>> {
                    libconfig_scanctx_discard_string(yyextra);
		    BEGIN INITIAL;
		    return(TOK_ERROR);
                  }
<LITERAL_STRING>[^'\r\n]+ {
            if(strlen(yytext) != (size_t)yyleng) {
			  yyextra->config->error_text =
			      "NUL byte is not allowed in literal strings";
				  yyextra->config->error_file =
				    libconfig_scanctx_current_filename(yyextra);
					yyextra->config->error_line =
					  libconfig_yyget_lineno(yyscanner);
					  libconfig_scanctx_discard_string(yyextra);
					  BEGIN INITIAL;
					  return(TOK_ERROR);
				}
				
                   libconfig_scanctx_append_string(yyextra, yytext);
                   }
<LITERAL_STRING>\' {
                   yylval->sval = libconfig_scanctx_take_string(yyextra);
		   BEGIN INITIAL;
		   return(TOK_LITERAL_STRING);
                  }

{include_open}    { BEGIN INCLUDE; }
<INCLUDE>[^\"\\]+ {
                    if(strlen(yytext) != (size_t)yyleng)
                    {
                      /* The path would be truncated at the NUL byte and a
                         different file opened. */
                      yyextra->config->error_text =
                        "NUL byte is not allowed in @include paths";
                      yyextra->config->error_file =
                        libconfig_scanctx_current_filename(yyextra);
                      yyextra->config->error_line =
                        libconfig_yyget_lineno(yyscanner);
                      BEGIN INITIAL;
                      return(TOK_ERROR);
                    }
                    libconfig_scanctx_append_string(yyextra, yytext);
                  }
<INCLUDE>\\\\     { libconfig_scanctx_append_char(yyextra, '\\'); }
<INCLUDE>\\\"     { libconfig_scanctx_append_char(yyextra, '\"'); }
<INCLUDE>\\       { libconfig_scanctx_append_char(yyextra, '\\'); }
<INCLUDE>\"       {
  const char *error = NULL;
  const char *path = libconfig_scanctx_take_string(yyextra);
  FILE *fp = libconfig_scanctx_push_include(yyextra, (void *)YY_CURRENT_BUFFER,
                                            path, &error);
  __delete(path);

  if(fp)
  {
    yyin = fp;
    yy_switch_to_buffer(yy_create_buffer(yyin, YY_BUF_SIZE, yyscanner),
                        yyscanner);
  }
  else if(error)
  {
    yyextra->config->error_text = error;
    yyextra->config->error_file = libconfig_scanctx_current_filename(yyextra);
    yyextra->config->error_line = libconfig_yyget_lineno(yyscanner);
    return TOK_ERROR;
  }
  BEGIN INITIAL;
}

\n|\r|\f|\a|\b|\v { /* ignore */ }
[ \t]+            { /* ignore */ }

\=|\:             { return(TOK_EQUALS); }
,                 { return(TOK_COMMA); }
\{                { return(TOK_GROUP_START); }
\}                { return(TOK_GROUP_END); }
{true}            { yylval->ival = 1; return(TOK_BOOLEAN); }
{false}           { yylval->ival = 0; return(TOK_BOOLEAN); }
{name}            { yylval->sval = yytext; return(TOK_NAME); }
{float}           { yylval->fval = libconfig_parse_double(yytext, yyextra->locale); return(TOK_FLOAT); }
{integer}         {
                    long long llval;
                    int is_long;

                    if(!libconfig_parse_integer(yytext, 10, &llval, &is_long))
                      return(TOK_ERROR);

                    if(is_long)
                    {
                      yylval->llval = llval;
                      return(TOK_INTEGER64);
                    }
                    else
                    {
                      yylval->ival = (int)llval;
                      return(TOK_INTEGER);
                    }
                  }
{integer64}       {
                    int is_long;

                    if(!libconfig_parse_integer(yytext, 10, &(yylval->llval),
                                                &is_long))
                      return(TOK_ERROR);

                    return(TOK_INTEGER64);
                  }
{bin}             {
                    long long llval;
                    int is_long;

                    if(!libconfig_parse_integer(yytext + 2, 2, &llval, &is_long))
                      return(TOK_ERROR);

                    if(is_long)
                    {
                      yylval->llval = llval;
                      return(TOK_BIN64);
                    }
                    else
                    {
                      yylval->ival = (int)llval;
                      return(TOK_BIN);
                    }
                  }
{oct}             {
                    long long llval;
                    int is_long;

                    if(!libconfig_parse_integer(yytext + 2, 8, &llval, &is_long))
                      return(TOK_ERROR);

                    if(is_long)
                    {
                      yylval->llval = llval;
                      return(TOK_OCT64);
                    }
                    else
                    {
                      yylval->ival = (int)llval;
                      return(TOK_OCT);
                    }
                  }
{hex}             {
                    long long llval;
                    int is_long;

                    if(!libconfig_parse_integer(yytext + 2, 16, &llval,
                                                &is_long))
                      return(TOK_ERROR);

                    if(is_long)
                    {
                      yylval->llval = llval;
                      return(TOK_HEX64);
                    }
                    else
                    {
                      yylval->ival = (int)llval;
                      return(TOK_HEX);
                    }
                  }
{timeinterval}    {
                    if(!libconfig_parse_time_interval(yytext,
						      &(yylval->tval.seconds),
						      &(yylval->tval.nanoseconds)))
		       return(TOK_ERROR);

		    return(TOK_TIME_INTERVAL);
                  }
\[                { return(TOK_ARRAY_START); }
\]                { return(TOK_ARRAY_END); }
\(                { return(TOK_LIST_START); }
\)                { return(TOK_LIST_END); }
;                 { return(TOK_SEMICOLON); }
.                 { return(TOK_GARBAGE); }

<<EOF>>           {
  const char *error = NULL;
  FILE *fp;

  if(yyin && ferror(yyin))
  {
    yyextra->config->error_text = "input in flex scanner failed";
    yyextra->config->error_file = libconfig_scanctx_current_filename(yyextra);
    yyextra->config->error_line = libconfig_yyget_lineno(yyscanner);
    clearerr(yyin);
    return TOK_ERROR;
  }

  /* Comments and strings end with the file they are in; don't let one
     that is still open carry over into the next or including file, and
     don't silently drop the rest of a top-level file either. */
  if(YY_START == SINGLE_LINE_COMMENT)
    BEGIN INITIAL;
  else if(YY_START != INITIAL)
  {
    yyextra->config->error_text = (yyextra->stack_depth > 0)
      ? "unexpected end of include file" : "unexpected end of file";
    yyextra->config->error_file = libconfig_scanctx_current_filename(yyextra);
    yyextra->config->error_line = libconfig_yyget_lineno(yyscanner);
    return TOK_ERROR;
  }

  fp = libconfig_scanctx_next_include_file(yyextra, &error);
  if(fp)
  {
    yyin = fp;
    yy_delete_buffer(YY_CURRENT_BUFFER, yyscanner);
    yy_switch_to_buffer(yy_create_buffer(yyin, YY_BUF_SIZE, yyscanner),
                        yyscanner);
  }
  else if(error)
  {
    yyextra->config->error_text = error;
    yyextra->config->error_file = libconfig_scanctx_current_filename(yyextra);
    yyextra->config->error_line = libconfig_yyget_lineno(yyscanner);
    return TOK_ERROR;
  }
  else
  {
    /* No more files in the current include list. */
    YY_BUFFER_STATE buf = (YY_BUFFER_STATE)libconfig_scanctx_pop_include(yyextra);
    if(buf)
    {
      yy_delete_buffer(YY_CURRENT_BUFFER, yyscanner);
      yy_switch_to_buffer(buf, yyscanner);
    }
    else
      yyterminate();
  }
}

%%

static int libconfig_yyread(char *buf, int max_size, FILE *input)
{
  int result;

  errno = 0;
  while((result = (int)fread(buf, 1, (size_t)max_size, input)) == 0
        && ferror(input))
  {
    if(errno != EINTR)
      break;
    errno = 0;
    clearerr(input);
  }

  return(result);
}

void *libconfig_yyalloc(size_t bytes, void *yyscanner)
{
  return(libconfig_malloc(bytes));
}

void *libconfig_yyrealloc(void *ptr, size_t bytes, void *yyscanner)
{
  return(libconfig_realloc(ptr, bytes));
}
