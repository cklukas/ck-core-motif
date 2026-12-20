/* 
 * Motif
 *
 * Copyright (c) 1987-2012, The Open Group. All rights reserved.
 *
 * These libraries and programs are free software; you can
 * redistribute them and/or modify them under the terms of the GNU
 * Lesser General Public License as published by the Free Software
 * Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * These libraries and programs are distributed in the hope that
 * they will be useful, but WITHOUT ANY WARRANTY; without even the
 * implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 * PURPOSE. See the GNU Lesser General Public License for more
 * details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with these librararies and programs; if not, write
 * to the Free Software Foundation, Inc., 51 Franklin Street, Fifth
 * Floor, Boston, MA 02110-1301 USA
*/ 
#ifdef REV_INFO
#ifndef lint
static char rcsid[] = "$TOG: wmldbcreate.c /main/8 1997/04/14 12:55:30 dbl $"
#endif
#endif

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

/*
 * This is the program creates binary databases from WML output.
 */


#include <stdio.h>
#include <limits.h>
#ifndef X_NOT_STDC_ENV
#include <stdlib.h>
#endif
#include <string.h>

#include <Mrm/MrmWidget.h> 
#include <Xm/Xm.h> 
#include <Xm/XmAll.h>
#include <Xm/MwmUtil.h>

#include <Dt/Editor.h>
#include <Dt/Help.h>
#include <Dt/HelpDialog.h>
#include <Dt/HelpQuickD.h>
#include <Dt/MenuButton.h>
#include <Dt/Print.h>
#include <Dt/TermPrim.h>
#include <Dt/Term.h>



/*
 * User supplied widget public.h and/or private.h files are to be added here
 * #ifdef for automatic use in uilwmdcreate script file
 */


/*
 * End of User supplied widget files
 */


#include "UilDBDef.h"
#include "UilLexPars.h"

#include "UilSymGen.h" /* from WML */
#include "UilSymArTy.h" /* from WML */
#include "UilSymRArg.h" /* from WML */
#include "UilSymArTa.h" /* from WML */
#include "UilSymReas.h" /* from WML */
#include "UilSymCtl.h" /* from WML */
#include "UilConst.h" /* from WML */
#include "UilSymNam.h" /* from WML */
#include "UilSymEnum.h" /* from WML */
#include "UilSymCSet.h" /* from WML */
#include "UilUrmClas.h" /* from WML */
#include "UilKeyTab.h"  /* from WML */
#include "UilSymChCl.h" /* from WML */
#include "UilSymChTa.h" /* from WML */

void emit_globals(void);
void emit_header(_db_header_ptr header);
void emit_chars(int	    table_id);
void emit_ints_and_string( int	    table_id);
void emit_char_table( int	table_id);
void emit_length_and_string( int	table_id);
void emit_shorts( int	    table_id);
void emit_int_and_table_shorts( int	    table_id);
void emit_ints( int	    table_id);
static void invalid_table_id(const char *emitter, int table_id);
static size_t checked_output_count(int count, const char *emitter,
                                   const char *description);

FILE *bfile, *afile;
int DEBUG=FALSE;
const char *outfilename = "motif.wmd";
const char *debugfilename = "motif.dbg";

static void
invalid_table_id(const char *emitter, int table_id)
{
    fprintf(stderr, "wmldbcreate: %s received invalid table id %d\n",
            emitter, table_id);
    exit(EXIT_FAILURE);
}

static size_t
checked_output_count(int count, const char *emitter, const char *description)
{
    if (count < 0)
    {
        fprintf(stderr, "wmldbcreate: %s has negative %s\n", emitter,
                description);
        exit(EXIT_FAILURE);
    }
    return (size_t)count;
}


int main(int argc, char **argv)
{
    int failed;

    for (argc--, argv++; argc; argc--, argv++)
	{
	if (strcmp("-debug", *argv) == 0) 
	    {
	    DEBUG=TRUE;
	    }
	else if ((strcmp("-o", *argv) == 0))
		 {
		 if (argc < 2) {
                     fprintf(stderr, "wmldbcreate: -o requires an output filename\n");
                     return 1;
                 }
                 outfilename = *++argv;
                 --argc;
		 }
	}

    bfile = fopen(outfilename, "wb");
    if (bfile == (FILE *) NULL)
	{
	printf("\nCouldnt't open %s", outfilename);
	exit (1);
	}
    if (DEBUG)
	{
	afile = fopen(debugfilename, "w");
	if (afile == (FILE *) NULL)
	    {
	    printf("\nCouldn't open %s", debugfilename);
	    exit (1);
	    }
	}

    emit_globals();

/*
 *   UilConst
 *   UilSymArty
 *   UilSymCset - parts of it
 *   UilSymChCl
 */
    emit_chars(Constraint_Tab);
    emit_chars(Argument_Type_Table_Value);
    emit_chars(Charset_Wrdirection_Table);
    emit_chars(Charset_Parsdirection_Table);
    emit_chars(Charset_Charsize_Table);
    emit_chars(Child_Class_Table); 
/*
 *    UilKeyTab
 */
    emit_ints_and_string (Key_Table);
    emit_ints_and_string (Key_Table_Case_Ins);
/*
 *   UilSymArTa
 *   UilSymCtl
 *   UilSymReas
 *   UilSymChTa
 */
    emit_char_table (Allowed_Argument_Table);
    emit_char_table (Allowed_Control_Table);
    emit_char_table (Allowed_Reason_Table);
    emit_char_table (Allowed_Child_Table);
/*
 *   UilSymCset
 *   UilSymNam
 *   UilUrmClas
 */
    emit_length_and_string (Charset_Xmstring_Names_Table);
    emit_length_and_string (Charset_Lang_Names_Table);
    emit_length_and_string (Uil_Widget_Names);
    emit_length_and_string (Uil_Argument_Names);
    emit_length_and_string (Uil_Reason_Names);
    emit_length_and_string (Uil_Enumval_names);
    emit_length_and_string (Uil_Charset_Names);
    emit_length_and_string (Uil_Widget_Funcs);
    emit_length_and_string (Uil_Argument_Toolkit_Names);
    emit_length_and_string (Uil_Reason_Toolkit_Names);
    emit_length_and_string (Uil_Children_Names);
/*
 *   UilSymCset
 *   UilSymEnum
 *   UilSymRArg
 *   UilUrmClas
 */
    emit_shorts (Charset_Lang_Codes_Table);
    emit_shorts (Argument_Enum_Set_Table);
    emit_shorts (Related_Argument_Table);
    emit_shorts (Uil_Gadget_Funcs);
    emit_shorts (Uil_Urm_Nondialog_Class);
    emit_shorts (Uil_Urm_Subtree_Resource);
/*
 *   UilSymEnum
 */
    emit_int_and_table_shorts(Enum_Set_Table);
/*
 *   UilSymEnum
 */
    emit_ints (Enumval_Values_Table);

    failed = ferror(bfile);
    if (fclose(bfile) != 0) failed = 1;
    if (DEBUG) {
        if (ferror(afile)) failed = 1;
        if (fclose(afile) != 0) failed = 1;
    }
    if (failed) fprintf(stderr, "wmldbcreate: failed to write output\n");
    return failed ? 1 : 0;
}


void emit_globals()
{
    _db_globals globals;

    globals.version = DB_Compiled_Version;
    globals.uil_max_arg = uil_max_arg;
    globals.uil_max_charset = uil_max_charset;
    globals.charset_lang_table_max = charset_lang_table_max;
    globals.uil_max_object = uil_max_object;
    globals.uil_max_reason = uil_max_reason;
    globals.uil_max_enumval = uil_max_enumval;
    globals.uil_max_enumset = uil_max_enumset;
    globals.key_k_keyword_count = key_k_keyword_count;
    globals.key_k_keyword_max_length = key_k_keyword_max_length;
    globals.uil_max_child = uil_max_child;
    
    fwrite (&globals, sizeof (_db_globals), 1, bfile);
    if (DEBUG)
	fprintf(afile, "%d %d %d %d %d %d %d %d %d %d ", globals.version,
		globals.uil_max_arg, globals.uil_max_charset, 
		globals.charset_lang_table_max, globals.uil_max_object,
		globals.uil_max_reason, globals.uil_max_enumval, 
		globals.uil_max_enumset, globals.key_k_keyword_count,
		globals.key_k_keyword_max_length);
    }



void emit_header(_db_header_ptr header)
{

    if (header == NULL)
    {
        fprintf(stderr, "wmldbcreate: missing table header\n");
        exit(EXIT_FAILURE);
    }
    (void)checked_output_count(header->table_size, "emit_header", "table size");
    (void)checked_output_count(header->num_items, "emit_header", "item count");

    fwrite (header, sizeof(_db_header), 1, bfile);
    if (DEBUG)
	fprintf(afile, 
		"\n\nTableId=%d, NumEntries=%d, TableSize=%d \n",
		 header->table_id, header->num_items, header->table_size);
    }



void emit_chars(int table_id)
{
    _db_header	    header;
    unsigned char   *ptr = NULL;
    int		    i;

    switch (table_id)
	{
	case Constraint_Tab:
	    /*
	     * NOTE: The first entry is not used but we copy it anyway
	     */
	    header.table_size = sizeof(constraint_tab_vec);
	    header.num_items = header.table_size;
	    header.table_id = Constraint_Tab;
	    ptr = constraint_tab;
	    break;
	case Argument_Type_Table_Value:
	    /*
	     * NOTE: The first entry is not used but we copy it anyway
	     */
	    header.table_size = sizeof(argument_type_table_vec);
	    header.num_items = header.table_size;
	    header.table_id = Argument_Type_Table_Value;
	    ptr = argument_type_table;
	    break;
	case Charset_Wrdirection_Table:
	    /*
	     * NOTE: The first entry is not used but we copy it anyway
	     */
	    header.table_size = sizeof(charset_wrdirection_table_vec);
	    header.num_items = header.table_size;
	    header.table_id = Charset_Wrdirection_Table;
	    ptr = charset_writing_direction_table;
	    break;
	case Charset_Parsdirection_Table:
	    /*
	     * NOTE: The first entry is not used but we copy it anyway
	     */
	    header.table_size = sizeof(charset_parsdirection_table_vec);
	    header.num_items = header.table_size;
	    header.table_id = Charset_Parsdirection_Table;
	    ptr = charset_parsing_direction_table;
	    break;
	case Charset_Charsize_Table:
	    /*
	     * NOTE: The first entry is not used but we copy it anyway
	     */
	    header.table_size = sizeof(charset_charsize_table_vec);
	    header.num_items = header.table_size;
	    header.table_id = Charset_Charsize_Table;
	    ptr = charset_character_size_table;
	    break;
	case Child_Class_Table:
	    /*
	     * NOTE: The first entry is not used but we copy it anyway
	     */
	    header.table_size = sizeof(child_class_table_vec);
	    header.num_items = header.table_size;
	    header.table_id = Child_Class_Table;
	    ptr = child_class_table;
	    break;
	default:
	    invalid_table_id("emit_chars", table_id);
	}

    emit_header(&header);

    fwrite (ptr, checked_output_count(header.table_size, "emit_chars",
                                      "table size"), 1, bfile);
    if (DEBUG)
	{
	for (i=0; i<header.num_items; i++)
	    {
	    fprintf(afile, "%d ", ptr[i]);
	    }
	}
}


void emit_ints_and_string(int table_id)
{
    _db_header		    header;
    key_keytable_entry_type *table = NULL;
    key_keytable_entry_type *serialized;
    int			    i;
    size_t                  item_count;
    size_t                  table_size;

    switch (table_id)
	{
	/*
	 * All tables are zero based unless otherwise noted
	 */
	case Key_Table:
	    header.table_size = sizeof(key_table_vec);
	    header.num_items = key_k_keyword_count;
	    header.table_id = Key_Table;
	    table = key_table;
	    break;
	case Key_Table_Case_Ins:
	    header.table_size = sizeof(key_table_case_ins_vec);
	    header.num_items = key_k_keyword_count;
	    header.table_id = Key_Table_Case_Ins;
	    table = key_table_case_ins;
	    break;
	default:
	    invalid_table_id("emit_ints_and_string", table_id);
	}

    table_size = checked_output_count(header.table_size,
                                      "emit_ints_and_string", "table size");
    item_count = checked_output_count(header.num_items,
                                      "emit_ints_and_string", "item count");
    if (table == NULL || item_count > table_size / sizeof(*table))
    {
        fprintf(stderr, "wmldbcreate: emit_ints_and_string has invalid key table\n");
        exit(EXIT_FAILURE);
    }

    serialized = (key_keytable_entry_type *)malloc(table_size);
    if (serialized == NULL)
    {
        fprintf(stderr, "wmldbcreate: unable to copy key table\n");
        exit(EXIT_FAILURE);
    }
    memcpy(serialized, table, table_size);
    for (i = 0; i < header.num_items; i++)
        serialized[i].at_name = NULL;

    emit_header(&header);

    fwrite (serialized, table_size, 1, bfile);
    free(serialized);
    for (i=0; i<header.num_items; i++)
        {
	fwrite (table[i].at_name, (size_t)table[i].b_length + 1U, 1, bfile);
	if (DEBUG)
	    fprintf (afile, "%d %d %d %d %s", table[i].b_class, table[i].b_subclass,
		 table[i].b_length, table[i].b_token, table[i].at_name);
	}
	       
}


void emit_char_table(int table_id)
{
    unsigned char **table = NULL;
    _db_header header;
    unsigned char *entry_vec;
    int i, j;
    int num_bits;

    if (uil_max_object < 0 || uil_max_object > INT_MAX - 7)
        checked_output_count(-1, "emit_char_table", "object count");
    num_bits = (uil_max_object + 7) / 8;

    switch (table_id)
	{
	/*
	 * All tables are 1 based unless otherwise specified
	 */
	case Allowed_Argument_Table:
	    header.table_size = sizeof(allowed_argument_table_vec);
	    header.num_items = uil_max_arg;
	    header.table_id = Allowed_Argument_Table;
	    table = allowed_argument_table;
	    break;
	case Allowed_Control_Table:
	    header.table_size = sizeof(allowed_control_table_vec);
	    header.num_items = uil_max_object;
	    header.table_id = Allowed_Control_Table;
	    table = allowed_control_table;
	    break;
	case Allowed_Reason_Table:
	    header.table_size = sizeof(allowed_reason_table_vec);
	    header.num_items = uil_max_reason;
	    header.table_id = Allowed_Reason_Table;
	    table = allowed_reason_table;
	    break;
	case Allowed_Child_Table:
	    header.table_size = sizeof(allowed_child_table_vec);
	    header.num_items = uil_max_child;
	    header.table_id = Allowed_Child_Table;
	    table = allowed_child_table;
	    break;
	default:
	    invalid_table_id("emit_char_table", table_id);
	}

    emit_header(&header);

    for (i=1; i<=header.num_items; i++)   /* First not used */
        {
        entry_vec = table[i];
	fwrite (entry_vec, (size_t)num_bits, 1, bfile);
	if (DEBUG)
	    {
	    for (j=0; j<num_bits; j++)
		{
		fprintf (afile, "%d, ", entry_vec[j]);
		}
	    fprintf (afile, "\n");
	    }
        }
}


void emit_length_and_string(int table_id)
{
    _db_header	header;
    int		*lengths;
    char	**table = NULL;
    int		i;
    size_t	length_count;
    size_t	string_length;

    switch (table_id)
	{
	/*
	 * all the tables are 1 based unless otherwise documented
	 */
	case Charset_Xmstring_Names_Table:
	    header.table_size = sizeof(charset_xmstring_names_table_vec);
	    header.num_items = uil_max_charset;
	    header.table_id = Charset_Xmstring_Names_Table;
	    table = charset_xmstring_names_table;
	    break;
	case Charset_Lang_Names_Table:
	    /*
	     * This table is 0 based
	     */
	    header.table_size = sizeof(charset_lang_names_table_vec);
	    header.num_items = charset_lang_table_max - 1;
	    header.table_id = Charset_Lang_Names_Table;
	    table = charset_lang_names_table;
	    break;
	case Uil_Widget_Names:
	    header.table_size = sizeof(uil_widget_names_vec);
	    header.num_items = uil_max_object;
	    header.table_id = Uil_Widget_Names;
	    table = uil_widget_names ;
	    break;
	case Uil_Argument_Names:
	    header.table_size = sizeof(uil_argument_names_vec);
	    header.num_items = uil_max_arg;
	    header.table_id = Uil_Argument_Names;
	    table = uil_argument_names;
	    break;
	case Uil_Reason_Names:
	    header.table_size = sizeof(uil_reason_names_vec);
	    header.num_items = uil_max_reason;
	    header.table_id = Uil_Reason_Names;
	    table = uil_reason_names;
	    break;
	case Uil_Enumval_names:
	    header.table_size = sizeof(uil_enumval_names_vec);
	    header.num_items = uil_max_enumval;
	    header.table_id = Uil_Enumval_names;
	    table = uil_enumval_names;
	    break;
	case Uil_Charset_Names:
	    header.table_size = sizeof(uil_charset_names_vec);
	    header.num_items = uil_max_charset;
	    header.table_id = Uil_Charset_Names;
	    table = uil_charset_names;
	    break;
	case Uil_Widget_Funcs:
	    header.table_size = sizeof(uil_widget_funcs_vec);
	    header.num_items = uil_max_object;
	    header.table_id = Uil_Widget_Funcs;
	    table = uil_widget_funcs;
	    break;
	case Uil_Argument_Toolkit_Names:
	    header.table_size = sizeof(uil_argument_toolkit_names_vec);
	    header.num_items = uil_max_arg;
	    header.table_id = Uil_Argument_Toolkit_Names;
	    table = uil_argument_toolkit_names;
	    break;
	case Uil_Reason_Toolkit_Names:
	    header.table_size = sizeof(uil_reason_toolkit_names_vec);
	    header.num_items = uil_max_reason;
	    header.table_id = Uil_Reason_Toolkit_Names;
	    table = uil_reason_toolkit_names;
	    break;
	case Uil_Children_Names:
	    header.table_size = sizeof(uil_child_names_vec);
	    header.num_items = uil_max_child;
	    header.table_id = Uil_Children_Names;
	    table = uil_child_names ;
	    break;
	default:
	    invalid_table_id("emit_length_and_string", table_id);
	}
    if ( header.num_items < 0 ||
         (size_t)header.num_items > (size_t)-1 / sizeof(int) - 1 )
        {
        fprintf (stderr, "wmldbcreate: invalid string table length\n");
        exit (EXIT_FAILURE);
        }
    length_count = (size_t)header.num_items + 1;
    lengths = (int *) malloc (sizeof (*lengths) * length_count);
    if ( lengths == NULL )
        {
        fprintf (stderr, "wmldbcreate: unable to allocate string table lengths\n");
        exit (EXIT_FAILURE);
        }

    emit_header(&header);
 
    for (i=0; i<=header.num_items; i++)
	{
	if (table[i] != NULL)
	    {
	    /*
	     * Add one to the length for the null terminator
	     */
	    string_length = strlen(table[i]);
	    if ( string_length >= INT_MAX )
		{
		fprintf (stderr, "wmldbcreate: string table entry is too long\n");
		free (lengths);
		exit (EXIT_FAILURE);
		}
	    lengths[i] = (int)string_length + 1;
	    }
	else
	    {
	    lengths[i] = 0;
	    }
	if (DEBUG)
	    fprintf (afile, "%d ", lengths[i]);
	}
    fwrite (lengths, sizeof (*lengths) * length_count, 1, bfile);
    for (i=0; i<=header.num_items; i++)
	{
	if (lengths[i])
	    {
	    /*
	     * lengths[i] already includes the terminator. The existing WMD
             * format has one additional byte per non-null string; write
             * deterministic padding rather than reading beyond the literal.
	     */
	    fwrite (table[i], checked_output_count(lengths[i],
	                                            "emit_length_and_string",
	                                            "string length"), 1, bfile);
            fputc(0, bfile);
	    if (DEBUG)
		fprintf (afile, "%s ", table[i]);
	    }
	}
    free (lengths);
}


void emit_shorts(int table_id)
{
    _db_header		header;
    unsigned short int	*ptr = NULL;
    int			i;

    switch (table_id)
	{
	/* 
	 * All tables are 1 based unless otherwise noted
	 */
	case Charset_Lang_Codes_Table:
	    /*
	     * 0 based table
	     */
	    header.table_size = sizeof(charset_lang_codes_table_vec);
	    header.num_items = charset_lang_table_max - 1;
	    header.table_id = Charset_Lang_Codes_Table;
	    ptr = charset_lang_codes_table;
	    break;
	case Argument_Enum_Set_Table:
	    header.table_size = sizeof(argument_enumset_table_vec);
	    header.num_items = uil_max_arg;
	    header.table_id = Argument_Enum_Set_Table;
	    ptr = argument_enumset_table;
	    break;
	case Related_Argument_Table:
	    header.table_size = sizeof(related_argument_table_vec);
	    header.num_items = uil_max_arg;
	    header.table_id = Related_Argument_Table;
	    ptr = related_argument_table;
	    break;
	case Uil_Gadget_Funcs:
	    header.table_size = sizeof(uil_gadget_variants_vec);
	    header.num_items = uil_max_object;
	    header.table_id = Uil_Gadget_Funcs;
	    ptr = uil_gadget_variants;
	    break;
	case Uil_Urm_Nondialog_Class:
	    header.table_size = sizeof(uil_urm_nondialog_class_vec);
	    header.num_items = uil_max_object;
	    header.table_id = Uil_Urm_Nondialog_Class;
	    ptr = uil_urm_nondialog_class;
	    break;
	case Uil_Urm_Subtree_Resource:
	    header.table_size = sizeof(uil_urm_subtree_resource_vec);
	    header.num_items = uil_max_object;
	    header.table_id = Uil_Urm_Subtree_Resource;
	    ptr = uil_urm_subtree_resource;
	    break;
	default:
	    invalid_table_id("emit_shorts", table_id);
	}

    emit_header(&header);

    fwrite (ptr, checked_output_count(header.table_size, "emit_shorts",
                                      "table size"), 1, bfile);
    if (DEBUG)
	{
	for (i=0; i<header.num_items; i++)
	    {
	    fprintf(afile, "%d ", ptr[i]);
	    }
	}
}


void emit_int_and_table_shorts(int table_id)
{
    _db_header		header;
    UilEnumSetDescDef	*table = NULL;
    UilEnumSetDescDef	*serialized;
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((__unused__))
#endif
    int			j, i;
    size_t              item_count;
    size_t              table_size;

    switch (table_id)
	{
	/*
	 * All tables are 1 based unless otherwise noted
	 */
	case Enum_Set_Table:
	    header.table_size = sizeof(enum_set_table_vec);
	    header.num_items = uil_max_enumset;
	    header.table_id = Enum_Set_Table;
	    table = enum_set_table;
	    break;
	default:
	    invalid_table_id("emit_int_and_table_shorts", table_id);
	}

    table_size = checked_output_count(header.table_size,
                                      "emit_int_and_table_shorts", "table size");
    item_count = checked_output_count(header.num_items,
                                      "emit_int_and_table_shorts", "item count");
    if (table == NULL || item_count >= table_size / sizeof(*table))
    {
        fprintf(stderr, "wmldbcreate: emit_int_and_table_shorts has invalid enum table\n");
        exit(EXIT_FAILURE);
    }

    serialized = (UilEnumSetDescDef *)malloc(table_size);
    if (serialized == NULL)
    {
        fprintf(stderr, "wmldbcreate: unable to copy enum table\n");
        exit(EXIT_FAILURE);
    }
    memcpy(serialized, table, table_size);
    for (i = 0; i <= header.num_items; i++)
        serialized[i].values = NULL;

    emit_header(&header);
    fwrite (serialized, table_size, 1, bfile);
    free(serialized);
    for (i=0; i<=header.num_items; i++) /* first is not used */
        {
	if (table[i].values_cnt > 0)
	    {
	    fwrite (table[i].values, sizeof (short) *
	            checked_output_count(table[i].values_cnt,
	                                 "emit_int_and_table_shorts", "value count"),
	            1, bfile);
	    }
	else if (table[i].values_cnt < 0)
	    checked_output_count(table[i].values_cnt,
	                         "emit_int_and_table_shorts", "value count");
        }
}


void emit_ints(int table_id)
{
    _db_header	header;
    int		*ptr = NULL;
    int		i;

    switch (table_id)
	/*
	 * all tables are 1 based unless otherwise noted
	 */
	{
	case Enumval_Values_Table:
	    header.table_size = sizeof(enumval_values_table_vec);
	    header.num_items = uil_max_enumval;
	    header.table_id = Enumval_Values_Table;
	    ptr = enumval_values_table;
	    break;
	default:
	    invalid_table_id("emit_ints", table_id);
	}

    emit_header(&header);

    fwrite (ptr, checked_output_count(header.table_size, "emit_ints",
                                      "table size"), 1, bfile);
    if (DEBUG)
	{
	for (i=0; i<header.num_items; i++)
	    {
	    fprintf(afile, "%d ", ptr[i]);
	    }
	}
}

