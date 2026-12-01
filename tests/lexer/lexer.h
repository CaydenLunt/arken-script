#ifndef ARKEN_LEXER_TESTS_H
#define ARKEN_LEXER_TESTS_H

void test_lexer_peek_valid_position(void);
void test_lexer_peek_last_byte(void);
void test_lexer_peek_end_of_source(void);
void test_lexer_peek_out_of_bounds(void);
void test_lexer_peek_empty_source(void);
void test_lexer_peek_null_source(void);
void test_lexer_peek_unsigned_byte(void);

void test_lexer_advance_valid_position(void);
void test_lexer_advance_last_byte(void);
void test_lexer_advance_out_of_bounds(void);
void test_lexer_advance_null_position(void);
void test_lexer_advance_null_source(void);
void test_lexer_advance_end_of_source(void);
void test_lexer_advance_multiple(void);

#endif
