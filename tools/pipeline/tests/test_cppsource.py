import unittest

from cppsource import block_end, code_lines


class CodeLines(unittest.TestCase):
    def test_blank_and_line_comments_are_not_code(self):
        text = "int a;\n\n// note\n   /// doc\nint b; // trailing\n"
        self.assertEqual(code_lines(text), {1, 5})

    def test_block_comment_over_several_lines(self):
        text = "/**\n * @brief Doc.\n */\nint f();\n/* a */ int g(); /* b\n c */\n"
        self.assertEqual(code_lines(text), {4, 5})

    def test_comment_markers_inside_strings_are_code(self):
        text = 'auto s = "// not a comment";\nauto t = "/* nor this";\nchar c = \'"\';\n'
        self.assertEqual(code_lines(text), {1, 2, 3})

    def test_escaped_quote_in_string(self):
        text = 'auto s = "a \\" // still string";\n// comment\n'
        self.assertEqual(code_lines(text), {1})

    def test_raw_string_spans_lines(self):
        text = 'auto s = R"x(\n// inside\n)x";\n// outside\n'
        self.assertEqual(code_lines(text), {1, 2, 3})

    def test_identifier_ending_in_R_is_not_a_raw_string(self):
        text = 'FOR"(" ;\n// c\n'
        self.assertEqual(code_lines(text), {1})

    def test_line_comment_continued_by_backslash(self):
        text = "// one \\\n two\nint x;\n"
        self.assertEqual(code_lines(text), {3})

    def test_unterminated_block_comment_and_string(self):
        self.assertEqual(code_lines("int a;\n/* open\nint b;\n"), {1})
        self.assertEqual(code_lines('auto s = "open\nint b;\n'), {1, 2})

    def test_digit_separator_is_code(self):
        self.assertEqual(code_lines("int n = 1'000'000;\n// c\n"), {1})


class BlockEnd(unittest.TestCase):
    def test_skips_captures_strings_comments_and_digit_separators(self):
        text = "{ f([a = X{ 1 }](int x) {\n  // }\n  s = \"}\"; n = 1'0; {\n  }\n c = '}';\n}); }\n"
        self.assertEqual(block_end(text, 1, 5), 6)
        self.assertEqual(block_end(text, 3, 20), 4)

    def test_no_block(self):
        self.assertIsNone(block_end("int x;\n", 1, 1))
        self.assertIsNone(block_end("void f() {\n", 1, 1))


if __name__ == "__main__":
    unittest.main()
