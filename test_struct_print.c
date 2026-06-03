/**
 * @file test_struct_print.c
 * @brief Unit tests for struct_print.h
 *
 * Covers:
 *   - is_printable_string()
 *   - Descriptor macros (field counts, offsets, sizes, names)
 *   - Single-value field printing (all scalar types)
 *   - String and array field printing
 *   - Nested struct printing
 *   - NULL / edge-case handling in struct_print_internal()
 *   - print_indent() output
 *   - print_hex_memory() output
 *
 * Build:
 *   gcc -std=c99 -Wall -Wextra -g -o test_struct_print test_struct_print.c
 *   ./test_struct_print
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

/* ---------- output capture ---------- */
static char g_output_buf[16384];
static size_t g_output_pos;

static void reset_output(void) {
    memset(g_output_buf, 0, sizeof(g_output_buf));
    g_output_pos = 0;
}

static void capture_printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(g_output_buf + g_output_pos,
                      sizeof(g_output_buf) - g_output_pos, fmt, ap);
    va_end(ap);
    if (n > 0) g_output_pos += (size_t)n;
}

/* ---------- configure struct_print.h ---------- */
#define STRUCT_PRINT_PRINTF capture_printf
#define STRUCT_PRINT_ENABLE
#include "struct_print.h"

/* ---------- minimal test harness ---------- */
static int g_tests_run;
static int g_tests_passed;
static int g_tests_failed;

#define TEST(name)                                       \
    do {                                                 \
        g_tests_run++;                                   \
        printf("  TEST %-50s ", #name);                  \
    } while (0)

#define PASS()                                           \
    do { g_tests_passed++; printf("[PASS]\n"); } while (0)

#define FAIL(msg)                                        \
    do {                                                 \
        g_tests_failed++;                                \
        printf("[FAIL]  %s  (line %d)\n", msg, __LINE__); \
    } while (0)

#define ASSERT_TRUE(cond, msg)                           \
    do { if (!(cond)) { FAIL(msg); return; } } while (0)

#define ASSERT_EQ_INT(a, b, msg)                         \
    do { if ((a) != (b)) { FAIL(msg); return; } } while (0)

#define ASSERT_STR_CONTAINS(haystack, needle, msg)       \
    do { if (strstr((haystack), (needle)) == NULL) {     \
        FAIL(msg); return; }                             \
    } while (0)

#define ASSERT_STR_NOT_CONTAINS(haystack, needle, msg)   \
    do { if (strstr((haystack), (needle)) != NULL) {     \
        FAIL(msg); return; }                             \
    } while (0)

/* ===================================================================
 *                      Test structs & descriptors
 * =================================================================== */

typedef struct {
    u8  byte_val;
    u16 short_val;
    u32 int_val;
    s8  sbyte_val;
    s16 sshort_val;
    s32 sint_val;
} ScalarStruct;

BEGIN_STRUCT_DESC(ScalarStruct, ScalarStruct_desc)
    FIELD_U8 (ScalarStruct, byte_val),
    FIELD_U16(ScalarStruct, short_val),
    FIELD_U32(ScalarStruct, int_val),
    FIELD_S8 (ScalarStruct, sbyte_val),
    FIELD_S16(ScalarStruct, sshort_val),
    FIELD_S32(ScalarStruct, sint_val)
END_STRUCT_DESC(ScalarStruct, ScalarStruct_desc)

typedef struct {
    float  f;
    double d;
} FloatStruct;

BEGIN_STRUCT_DESC(FloatStruct, FloatStruct_desc)
    FIELD_FLOAT (FloatStruct, f),
    FIELD_DOUBLE(FloatStruct, d)
END_STRUCT_DESC(FloatStruct, FloatStruct_desc)

typedef struct {
    u8 name[32];
    u8 data[8];
} StringStruct;

BEGIN_STRUCT_DESC(StringStruct, StringStruct_desc)
    FIELD_STRING(StringStruct, name),
    FIELD_ARRAY (StringStruct, data, FIELD_TYPE_U8)
END_STRUCT_DESC(StringStruct, StringStruct_desc)

typedef struct {
    u16 arr16[4];
    s32 arr32[3];
} ArrayStruct;

BEGIN_STRUCT_DESC(ArrayStruct, ArrayStruct_desc)
    FIELD_ARRAY(ArrayStruct, arr16, FIELD_TYPE_U16),
    FIELD_ARRAY(ArrayStruct, arr32, FIELD_TYPE_S32)
END_STRUCT_DESC(ArrayStruct, ArrayStruct_desc)

typedef struct {
    u8 id;
} Inner;

BEGIN_STRUCT_DESC(Inner, Inner_desc)
    FIELD_U8(Inner, id)
END_STRUCT_DESC(Inner, Inner_desc)

typedef struct {
    u32   tag;
    Inner inner;
} Outer;

BEGIN_STRUCT_DESC(Outer, Outer_desc)
    FIELD_U32   (Outer, tag),
    FIELD_STRUCT(Outer, inner, Inner_desc)
END_STRUCT_DESC(Outer, Outer_desc)

typedef struct {
    u16 big_arr[20];
} BigArrayStruct;

BEGIN_STRUCT_DESC(BigArrayStruct, BigArrayStruct_desc)
    FIELD_ARRAY(BigArrayStruct, big_arr, FIELD_TYPE_U16)
END_STRUCT_DESC(BigArrayStruct, BigArrayStruct_desc)

/* ===================================================================
 *                      is_printable_string tests
 * =================================================================== */

static void test_ips_normal_string(void) {
    TEST(is_printable_string_normal);
    const u8 s[] = "hello";
    ASSERT_EQ_INT(1, is_printable_string(s, sizeof(s)), "normal string");
    PASS();
}

static void test_ips_empty(void) {
    TEST(is_printable_string_empty);
    ASSERT_EQ_INT(0, is_printable_string((const u8*)"", 0), "zero length");
    PASS();
}

static void test_ips_only_null(void) {
    TEST(is_printable_string_only_null);
    const u8 s[] = {0};
    ASSERT_EQ_INT(0, is_printable_string(s, 1), "single null byte -> no printable chars");
    PASS();
}

static void test_ips_binary(void) {
    TEST(is_printable_string_binary);
    const u8 s[] = {0x01, 0x02, 0xFF, 0x00};
    ASSERT_EQ_INT(0, is_printable_string(s, 4), "binary data");
    PASS();
}

static void test_ips_no_null_all_printable(void) {
    TEST(is_printable_string_no_null_all_printable);
    const u8 s[] = {'A', 'B', 'C'};
    ASSERT_EQ_INT(1, is_printable_string(s, 3), "no null but all printable");
    PASS();
}

static void test_ips_no_null_with_nonprintable(void) {
    TEST(is_printable_string_no_null_with_nonprintable);
    const u8 s[] = {'A', 0x01, 'C'};
    ASSERT_EQ_INT(0, is_printable_string(s, 3), "non-printable byte without null");
    PASS();
}

static void test_ips_null_in_middle(void) {
    TEST(is_printable_string_null_in_middle);
    const u8 s[] = {'H', 'i', 0, 'x', 'y'};
    ASSERT_EQ_INT(1, is_printable_string(s, 5), "null-terminated early");
    PASS();
}

static void test_ips_space_chars(void) {
    TEST(is_printable_string_space);
    const u8 s[] = {0x20, 0x7E, 0};
    ASSERT_EQ_INT(1, is_printable_string(s, 3), "boundary printable chars");
    PASS();
}

static void test_ips_below_space(void) {
    TEST(is_printable_string_below_space);
    const u8 s[] = {0x1F, 0};
    ASSERT_EQ_INT(0, is_printable_string(s, 2), "char below 0x20");
    PASS();
}

static void test_ips_above_tilde(void) {
    TEST(is_printable_string_above_tilde);
    const u8 s[] = {0x7F, 0};
    ASSERT_EQ_INT(0, is_printable_string(s, 2), "char above 0x7E");
    PASS();
}

/* ===================================================================
 *                      Descriptor macro tests
 * =================================================================== */

static void test_desc_field_count(void) {
    TEST(descriptor_field_count);
    ASSERT_EQ_INT(6, (int)ScalarStruct_desc.field_count, "ScalarStruct has 6 fields");
    ASSERT_EQ_INT(2, (int)FloatStruct_desc.field_count, "FloatStruct has 2 fields");
    ASSERT_EQ_INT(2, (int)StringStruct_desc.field_count, "StringStruct has 2 fields");
    ASSERT_EQ_INT(2, (int)Outer_desc.field_count, "Outer has 2 fields");
    PASS();
}

static void test_desc_struct_name(void) {
    TEST(descriptor_struct_name);
    ASSERT_TRUE(strcmp(ScalarStruct_desc.struct_name, "ScalarStruct") == 0, "name");
    ASSERT_TRUE(strcmp(FloatStruct_desc.struct_name, "FloatStruct") == 0, "name");
    PASS();
}

static void test_desc_struct_size(void) {
    TEST(descriptor_struct_size);
    ASSERT_EQ_INT((int)sizeof(ScalarStruct), (int)ScalarStruct_desc.struct_size, "size");
    ASSERT_EQ_INT((int)sizeof(FloatStruct), (int)FloatStruct_desc.struct_size, "size");
    PASS();
}

static void test_desc_field_names(void) {
    TEST(descriptor_field_names);
    ASSERT_TRUE(strcmp(ScalarStruct_desc.fields[0].name, "byte_val") == 0, "f0");
    ASSERT_TRUE(strcmp(ScalarStruct_desc.fields[1].name, "short_val") == 0, "f1");
    ASSERT_TRUE(strcmp(ScalarStruct_desc.fields[5].name, "sint_val") == 0, "f5");
    PASS();
}

static void test_desc_field_offsets(void) {
    TEST(descriptor_field_offsets);
    ASSERT_EQ_INT((int)offsetof(ScalarStruct, byte_val),
                  (int)ScalarStruct_desc.fields[0].offset, "offset byte_val");
    ASSERT_EQ_INT((int)offsetof(ScalarStruct, int_val),
                  (int)ScalarStruct_desc.fields[2].offset, "offset int_val");
    PASS();
}

static void test_desc_field_types(void) {
    TEST(descriptor_field_types);
    ASSERT_EQ_INT(FIELD_TYPE_U8,     ScalarStruct_desc.fields[0].type, "u8 type");
    ASSERT_EQ_INT(FIELD_TYPE_U16,    ScalarStruct_desc.fields[1].type, "u16 type");
    ASSERT_EQ_INT(FIELD_TYPE_U32,    ScalarStruct_desc.fields[2].type, "u32 type");
    ASSERT_EQ_INT(FIELD_TYPE_S8,     ScalarStruct_desc.fields[3].type, "s8 type");
    ASSERT_EQ_INT(FIELD_TYPE_S16,    ScalarStruct_desc.fields[4].type, "s16 type");
    ASSERT_EQ_INT(FIELD_TYPE_S32,    ScalarStruct_desc.fields[5].type, "s32 type");
    ASSERT_EQ_INT(FIELD_TYPE_FLOAT,  FloatStruct_desc.fields[0].type, "float type");
    ASSERT_EQ_INT(FIELD_TYPE_DOUBLE, FloatStruct_desc.fields[1].type, "double type");
    PASS();
}

static void test_desc_string_array_count(void) {
    TEST(descriptor_string_array_count);
    ASSERT_EQ_INT(32, (int)StringStruct_desc.fields[0].array_count, "name[32]");
    ASSERT_EQ_INT(8,  (int)StringStruct_desc.fields[1].array_count, "data[8]");
    PASS();
}

static void test_desc_nested_pointer(void) {
    TEST(descriptor_nested_pointer);
    ASSERT_EQ_INT(FIELD_TYPE_STRUCT, Outer_desc.fields[1].type, "nested type");
    ASSERT_TRUE(Outer_desc.fields[1].nested_desc == &Inner_desc, "nested desc ptr");
    ASSERT_TRUE(Outer_desc.fields[0].nested_desc == NULL, "non-nested is NULL");
    PASS();
}

/* ===================================================================
 *                      Scalar field print tests
 * =================================================================== */

static void test_print_u8(void) {
    TEST(print_u8);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.byte_val = 42;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "byte_val: 42 (0x2A)", "u8 value");
    PASS();
}

static void test_print_u16(void) {
    TEST(print_u16);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.short_val = 1000;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "short_val: 1000 (0x03E8)", "u16 value");
    PASS();
}

static void test_print_u32(void) {
    TEST(print_u32);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.int_val = 0xDEADBEEF;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "int_val: 3735928559 (0xDEADBEEF)", "u32 value");
    PASS();
}

static void test_print_s8(void) {
    TEST(print_s8);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.sbyte_val = -1;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "sbyte_val: -1 (0xFF)", "s8 negative");
    PASS();
}

static void test_print_s16(void) {
    TEST(print_s16);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.sshort_val = -500;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "sshort_val: -500", "s16 negative");
    PASS();
}

static void test_print_s32(void) {
    TEST(print_s32);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.sint_val = -999;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "sint_val: -999", "s32 negative");
    PASS();
}

static void test_print_float(void) {
    TEST(print_float);
    FloatStruct fs;
    fs.f = 3.14f;
    fs.d = 0.0;
    reset_output();
    struct_print("fs", &fs, &FloatStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "f: 3.14", "float value");
    PASS();
}

static void test_print_double(void) {
    TEST(print_double);
    FloatStruct fs;
    fs.f = 0.0f;
    fs.d = 2.718281828;
    reset_output();
    struct_print("fs", &fs, &FloatStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "d: 2.718282", "double value");
    PASS();
}

/* ===================================================================
 *                      String / array print tests
 * =================================================================== */

static void test_print_string_field(void) {
    TEST(print_string_field);
    StringStruct ss;
    memset(&ss, 0, sizeof(ss));
    strcpy((char*)ss.name, "Hello");
    reset_output();
    struct_print("ss", &ss, &StringStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "name: \"Hello\"", "string value");
    PASS();
}

static void test_print_u8_array_printable(void) {
    TEST(print_u8_array_printable);
    StringStruct ss;
    memset(&ss, 0, sizeof(ss));
    memcpy(ss.data, "ABCD", 5);
    reset_output();
    struct_print("ss", &ss, &StringStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "data: \"ABCD\"", "u8 array as string");
    PASS();
}

static void test_print_u8_array_binary(void) {
    TEST(print_u8_array_binary);
    StringStruct ss;
    memset(&ss, 0, sizeof(ss));
    ss.data[0] = 0x01;
    ss.data[1] = 0x02;
    ss.data[2] = 0xFF;
    reset_output();
    struct_print("ss", &ss, &StringStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "data: [", "binary as array");
    PASS();
}

static void test_print_u16_array(void) {
    TEST(print_u16_array);
    ArrayStruct as;
    memset(&as, 0, sizeof(as));
    as.arr16[0] = 10; as.arr16[1] = 20;
    as.arr16[2] = 30; as.arr16[3] = 40;
    reset_output();
    struct_print("as", &as, &ArrayStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "arr16: [10, 20, 30, 40]", "u16 array");
    PASS();
}

static void test_print_s32_array(void) {
    TEST(print_s32_array);
    ArrayStruct as;
    memset(&as, 0, sizeof(as));
    as.arr32[0] = -1; as.arr32[1] = 0; as.arr32[2] = 100;
    reset_output();
    struct_print("as", &as, &ArrayStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "arr32: [-1, 0, 100]", "s32 array");
    PASS();
}

static void test_print_big_array_truncation(void) {
    TEST(print_big_array_truncation);
    BigArrayStruct ba;
    int i;
    for (i = 0; i < 20; i++) ba.big_arr[i] = (u16)(i + 1);
    reset_output();
    struct_print("ba", &ba, &BigArrayStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "...", "truncated with ...");
    PASS();
}

/* ===================================================================
 *                      Nested struct print tests
 * =================================================================== */

static void test_print_nested(void) {
    TEST(print_nested_struct);
    Outer o;
    memset(&o, 0, sizeof(o));
    o.tag = 99;
    o.inner.id = 7;
    reset_output();
    struct_print("o", &o, &Outer_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "tag: 99", "outer field");
    ASSERT_STR_CONTAINS(g_output_buf, "Inner", "nested struct name");
    ASSERT_STR_CONTAINS(g_output_buf, "id: 7", "inner field");
    PASS();
}

/* ===================================================================
 *                      NULL / edge-case tests
 * =================================================================== */

static void test_print_null_data(void) {
    TEST(print_null_data);
    reset_output();
    struct_print_internal("x", NULL, &ScalarStruct_desc, 0);
    ASSERT_STR_CONTAINS(g_output_buf, "NULL", "NULL data pointer");
    PASS();
}

static void test_print_null_desc(void) {
    TEST(print_null_desc);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    reset_output();
    struct_print_internal("x", &s, NULL, 0);
    ASSERT_STR_CONTAINS(g_output_buf, "NULL", "NULL descriptor");
    PASS();
}

static void test_print_empty_varname(void) {
    TEST(print_empty_varname);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    reset_output();
    struct_print("", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "ScalarStruct", "struct name shown");
    ASSERT_STR_NOT_CONTAINS(g_output_buf, "Struct:  [", "no empty var name prefix");
    PASS();
}

static void test_print_header_info(void) {
    TEST(print_header_address_size);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "Address:", "address shown");
    ASSERT_STR_CONTAINS(g_output_buf, "Size:", "size shown");
    PASS();
}

/* ===================================================================
 *                      print_indent tests
 * =================================================================== */

static void test_print_indent_zero(void) {
    TEST(print_indent_zero);
    reset_output();
    print_indent(0);
    ASSERT_EQ_INT(0, (int)g_output_pos, "no output for indent 0");
    PASS();
}

static void test_print_indent_one(void) {
    TEST(print_indent_one);
    reset_output();
    print_indent(1);
    ASSERT_EQ_INT(STRUCT_PRINT_INDENT_SPACES, (int)g_output_pos, "indent 1");
    PASS();
}

static void test_print_indent_two(void) {
    TEST(print_indent_two);
    reset_output();
    print_indent(2);
    ASSERT_EQ_INT(2 * STRUCT_PRINT_INDENT_SPACES, (int)g_output_pos, "indent 2");
    PASS();
}

/* ===================================================================
 *                      print_hex_memory tests
 * =================================================================== */

static void test_hex_memory_basic(void) {
    TEST(hex_memory_basic);
    const u8 data[] = {0xAB, 0xCD};
    reset_output();
    print_hex_memory(data, 2, 16, 0);
    ASSERT_STR_CONTAINS(g_output_buf, "AB", "hex AB");
    ASSERT_STR_CONTAINS(g_output_buf, "CD", "hex CD");
    PASS();
}

static void test_hex_memory_truncation(void) {
    TEST(hex_memory_truncation);
    u8 data[32];
    int i;
    for (i = 0; i < 32; i++) data[i] = (u8)i;
    reset_output();
    print_hex_memory(data, 32, 4, 0);
    ASSERT_STR_CONTAINS(g_output_buf, "...", "truncated");
    PASS();
}

/* ===================================================================
 *                      Boundary-value scalar tests
 * =================================================================== */

static void test_print_u8_max(void) {
    TEST(print_u8_max);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.byte_val = 255;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "byte_val: 255 (0xFF)", "u8 max");
    PASS();
}

static void test_print_u8_zero(void) {
    TEST(print_u8_zero);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.byte_val = 0;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "byte_val: 0 (0x00)", "u8 zero");
    PASS();
}

static void test_print_s8_min(void) {
    TEST(print_s8_min);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.sbyte_val = -128;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "sbyte_val: -128", "s8 min");
    PASS();
}

static void test_print_s8_max(void) {
    TEST(print_s8_max);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.sbyte_val = 127;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "sbyte_val: 127", "s8 max");
    PASS();
}

static void test_print_u32_max(void) {
    TEST(print_u32_max);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.int_val = 0xFFFFFFFF;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "int_val: 4294967295 (0xFFFFFFFF)", "u32 max");
    PASS();
}

/* ===================================================================
 *                      Empty string tests
 * =================================================================== */

static void test_print_empty_string(void) {
    TEST(print_empty_string);
    StringStruct ss;
    memset(&ss, 0, sizeof(ss));
    reset_output();
    struct_print("ss", &ss, &StringStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "name: \"\"", "empty string");
    PASS();
}

/* ===================================================================
 *                      Hex memory in field output
 * =================================================================== */

static void test_hex_memory_in_field(void) {
    TEST(hex_memory_in_field);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    s.byte_val = 0xAB;
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "Memory:", "hex memory shown");
    PASS();
}

/* ===================================================================
 *                      Varname display test
 * =================================================================== */

static void test_print_varname_display(void) {
    TEST(print_varname_display);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    reset_output();
    struct_print("my_var", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "Struct: my_var [ScalarStruct]", "varname");
    PASS();
}

/* ===================================================================
 *                      Offset display test
 * =================================================================== */

static void test_print_offset_display(void) {
    TEST(print_offset_display);
    ScalarStruct s;
    memset(&s, 0, sizeof(s));
    reset_output();
    struct_print("s", &s, &ScalarStruct_desc);
    ASSERT_STR_CONTAINS(g_output_buf, "[+0x0000]", "offset for first field");
    PASS();
}

/* ===================================================================
 *                      main
 * =================================================================== */

int main(void) {
    printf("=== struct_print.h unit tests ===\n\n");

    printf("[is_printable_string]\n");
    test_ips_normal_string();
    test_ips_empty();
    test_ips_only_null();
    test_ips_binary();
    test_ips_no_null_all_printable();
    test_ips_no_null_with_nonprintable();
    test_ips_null_in_middle();
    test_ips_space_chars();
    test_ips_below_space();
    test_ips_above_tilde();

    printf("\n[Descriptor macros]\n");
    test_desc_field_count();
    test_desc_struct_name();
    test_desc_struct_size();
    test_desc_field_names();
    test_desc_field_offsets();
    test_desc_field_types();
    test_desc_string_array_count();
    test_desc_nested_pointer();

    printf("\n[Scalar field printing]\n");
    test_print_u8();
    test_print_u16();
    test_print_u32();
    test_print_s8();
    test_print_s16();
    test_print_s32();
    test_print_float();
    test_print_double();

    printf("\n[String / array printing]\n");
    test_print_string_field();
    test_print_u8_array_printable();
    test_print_u8_array_binary();
    test_print_u16_array();
    test_print_s32_array();
    test_print_big_array_truncation();

    printf("\n[Nested struct]\n");
    test_print_nested();

    printf("\n[NULL / edge cases]\n");
    test_print_null_data();
    test_print_null_desc();
    test_print_empty_varname();
    test_print_header_info();

    printf("\n[print_indent]\n");
    test_print_indent_zero();
    test_print_indent_one();
    test_print_indent_two();

    printf("\n[print_hex_memory]\n");
    test_hex_memory_basic();
    test_hex_memory_truncation();

    printf("\n[Boundary values]\n");
    test_print_u8_max();
    test_print_u8_zero();
    test_print_s8_min();
    test_print_s8_max();
    test_print_u32_max();

    printf("\n[String edge cases]\n");
    test_print_empty_string();

    printf("\n[Output format]\n");
    test_hex_memory_in_field();
    test_print_varname_display();
    test_print_offset_display();

    printf("\n=================================\n");
    printf("Results: %d run, %d passed, %d failed\n",
           g_tests_run, g_tests_passed, g_tests_failed);
    printf("=================================\n");

    return g_tests_failed > 0 ? 1 : 0;
}
