/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library implemention
 *
 * The EXT-ARCH rules: architecture documents (Cyberiada-GraphML-Architecture-1.0)
 *
 * Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see https://www.gnu.org/licenses/
 *
 * ----------------------------------------------------------------------------- */

#ifndef __CYBERIADA_ARCH_H
#define __CYBERIADA_ARCH_H

#include "cyberiadaml.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CYBERIADA_ARCH_ROOT_DEFAULT_ID "G"

	/* Parse a body into records by the grammar of 6.9: the chunks between the blank lines,
	   the first line name/ value, the next lines continue the value; a chunk without a name
	   is kept whole under the empty name, so a draft is written back as it was */
	int cyberiada_arch_parse_records(const char* text, CyberiadaMetaStringList** records);

	/* The body of the records, NULL for none; the caller frees it */
	int cyberiada_arch_encode_records(const CyberiadaMetaStringList* records, char** text);

	/* The metainformation of an architecture: every parameter a string in its order,
	   no standard version and no flags */
	CyberiadaMetainformation* cyberiada_arch_new_meta(void);
	int cyberiada_arch_decode_meta(CyberiadaDocument* doc, const char* text, int strict);

	/* Check the EXT-ARCH rules of an architecture (compat-tests testing spec 2.10, rules
	   ARCH-1..8); CYBERIADA_ARCH_ERROR at the first violation (the strict mode) */
	int cyberiada_check_arch(const CyberiadaDocument* doc);

#ifdef __cplusplus
}
#endif

#endif
