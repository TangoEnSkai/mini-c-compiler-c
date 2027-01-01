import unittest

from minic import TestCase, minic


class Scanner(TestCase):
    def tokens(self, source):
        status, out, err = minic("--emit=tokens", "-", stdin=source)
        self.assertEqual((status, err), (0, ""))
        lines = [line.split("\t", 1) for line in out.splitlines()]
        self.assertEqual(lines[-1][1], "end of file")
        return [(position, text) for position, text in lines[:-1]]

    def texts(self, source):
        return [text.strip("'") for _, text in self.tokens(source)]

    def test_every_token(self):
        words = "! != % %= && ( ) * *= + ++ += , - -- -= / /= ; < <= = == > >= [ ] const else if int return void while { || }"
        self.assertEqual(self.texts(words), words.split())

    def test_tokens_need_no_spaces(self):
        # The original scanner lost the character after every token of variable length.
        self.assertEqual(
            self.texts("main(){i=a1+23;x[0]++;}"),
            "main ( ) { i = a1 + 23 ; x [ 0 ] ++ ; }".split(),
        )
        # A slash must not be taken for the start of a comment because of its neighbours.
        self.assertEqual(self.texts("a/2/b*c/ /d"), "a / 2 / b * c / / d".split())

    def test_longest_match(self):
        self.assertEqual(self.texts("a+++b---c<==d"), "a ++ + b -- - c <= = d".split())

    def test_keywords_and_identifiers(self):
        self.assertEqual(self.texts("whiles _if INT else1 IDENT END"), ["whiles", "_if", "INT", "else1", "IDENT", "END"])

    def test_long_identifier(self):
        # The original scanner wrote identifiers of 12 or more characters past the end of a buffer.
        for length in (11, 12, 13, 100_000):
            self.assertEqual(self.texts("x" * length), ["x" * length])

    def test_numbers(self):
        cases = {"0": 0, "7": 7, "007": 7, "017": 15, "0x1f": 31, "0X1F": 31, "0xAbC": 2748,
                 "2147483647": 2147483647, "0x7fffffff": 2147483647, "017777777777": 2147483647}  # fmt: skip
        for source, value in cases.items():
            with self.subTest(source):
                self.assertEqual(self.texts(source), [str(value)])

    def test_invalid_numbers(self):
        for source in ("08", "019", "0x", "0xg", "12ab", "1_000"):
            with self.subTest(source):
                self.assert_errors(source, f"1:1: invalid number '{source}'", args=["--emit=tokens"])

    def test_numbers_out_of_range(self):
        for source in ("2147483648", "0x80000000", "020000000000", "9" * 100):
            with self.subTest(source):
                self.assert_errors(source, f"1:1: number {source} is too large", args=["--emit=tokens"])

    def test_comments(self):
        self.assertEqual(self.texts("a // b\nc /* d\n * e **/ f /**/ g //"), ["a", "c", "f", "g"])

    def test_unterminated_comment(self):
        for source in ("x /* abc", "x /*", "x /* *", "x /*/"):
            with self.subTest(source):
                self.assert_errors(source, "1:3: comment is not terminated", args=["--emit=tokens"])

    def test_invalid_characters(self):
        cases = {
            b"?": "1:1: invalid character '?'",
            b"&": "1:1: invalid character '&'; did you mean '&&'?",
            b"|": "1:1: invalid character '|'; did you mean '||'?",
            b"\0": "1:1: invalid character with code 0x00",
            b"\xff": "1:1: invalid character with code 0xff",
            "é".encode(): "1:1: invalid character with code 0xc3",
        }
        for source, error in cases.items():
            with self.subTest(source):
                self.assert_errors(source, error, args=["--emit=tokens"])

    def test_scanning_continues_after_errors(self):
        self.assert_errors("a ? b\n$", "1:3: invalid character '?'", "2:1: invalid character '$'", args=["--emit=tokens"])

    def test_positions(self):
        self.assertEqual(
            [position for position, _ in self.tokens("int a;\n\n  a /* x\n */ <= 1")],
            ["1:1", "1:5", "1:6", "3:3", "4:5", "4:8"],
        )


if __name__ == "__main__":
    unittest.main()
