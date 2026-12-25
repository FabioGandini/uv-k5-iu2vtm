/* IU2VTM: tiny sprintf()/snprintf() for the UV-K5 V1.
 *
 * Replaces external/printf (4 times bigger). Supports what this firmware
 * uses and nothing else:
 *   %% %c %s %d %i %u %x %X %o
 *   flags '0' and ' ', width, precision (numbers or '*') for %s
 */

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "external/printf/printf.h"

int vsnprintf_(char *out, size_t size, const char *fmt, va_list va)
{
	size_t n = 0;

	while (*fmt)
	{
		char         num[12];
		const char  *s     = num;
		unsigned int len   = 1;
		unsigned int width = 0;
		unsigned int prec  = ~0u;
		char         pad   = ' ';
		char         sign  = 0;
		char         c     = *fmt++;

		num[0] = c;
		if (c == '%')
		{
			for (;; fmt++)
			{
				if (*fmt == '0')
					pad = '0';
				else if (*fmt == ' ')
					sign = ' ';
				else
					break;
			}

			for (unsigned int *p = &width;; p = &prec, prec = 0, fmt++)
			{
				if (*fmt == '*')
				{
					*p = va_arg(va, unsigned int);
					fmt++;
				}
				while (*fmt >= '0' && *fmt <= '9')
					*p = *p * 10 + *fmt++ - '0';
				if (*fmt != '.')
					break;
			}

			c      = *fmt++;
			num[0] = c;
			if (c == 'c')
				num[0] = va_arg(va, int);
			else if (c == 's')
			{
				s = va_arg(va, const char *);
				for (len = 0; len < prec && s[len]; len++) {}
			}
			else if (c != '%')
			{
				unsigned int v    = va_arg(va, unsigned int);
				unsigned int base = 10;
				char        *p    = num + sizeof(num);

				if (c == 'o')
					base = 8;
				else if ((c | 0x20) == 'x')
					base = 16;
				else if (c != 'u')
				{
					if ((int)v < 0)
					{
						v    = -v;
						sign = '-';
					}
				}

				do {
					const unsigned int d = v % base;
					*--p = d + ((d < 10) ? '0' : c - 'X' + 'A' - 10);
					v /= base;
				} while (v);

				// the zeros go between the sign and the digits
				len = num + sizeof(num) - p;
				if (pad == '0' && sign)
					width--;
				while (pad == '0' && len < width && p > num + 1)
				{
					*--p = '0';
					len++;
				}
				if (sign)
				{
					*--p = sign;
					len++;
				}
				s = p;
			}
		}

		for (; width > len; width--)
			if (++n < size)
				*out++ = ' ';
		while (len--)
		{
			if (++n < size)
				*out++ = *s;
			s++;
		}
	}

	if (size)
		*out = 0;

	return n;
}

int snprintf_(char *out, size_t size, const char *fmt, ...)
{
	va_list va;
	va_start(va, fmt);
	const int n = vsnprintf_(out, size, fmt, va);
	va_end(va);
	return n;
}

int sprintf_(char *out, const char *fmt, ...)
{
	va_list va;
	va_start(va, fmt);
	const int n = vsnprintf_(out, 0x7FFF, fmt, va);
	va_end(va);
	return n;
}
