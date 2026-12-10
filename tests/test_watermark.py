import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


PROGRAM = Path(sys.argv.pop(1)).resolve()
EXAMPLES = Path(__file__).resolve().parents[1] / "examples"


class WatermarkTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)
        self.output = self.directory / "result with spaces.bmp"
        self.original = EXAMPLES / "original.bmp"
        self.mark = EXAMPLES / "watermark.bmp"
        self.expected = (EXAMPLES / "expected.bmp").read_bytes()

    def run_program(self, *paths):
        return subprocess.run([PROGRAM, *paths], capture_output=True, text=True)

    def assert_error(self, result, message):
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(message, result.stderr)

    def test_example_matches_expected_bmp(self):
        result = self.run_program(self.original, self.mark, self.output)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.output.read_bytes(), self.expected)

        second_output = self.directory / "reloaded.bmp"
        result = self.run_program(self.output, self.output, second_output)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(second_output.read_bytes(), self.expected)

    def test_landscape_example_matches_expected_bmp(self):
        landscape = EXAMPLES / "landscape"
        if not landscape.exists():
            landscape = self.directory / "landscape"
            subprocess.run([sys.executable, EXAMPLES / "make_landscape.py", landscape], check=True)
        result = self.run_program(
            landscape / "original.bmp", landscape / "watermark.bmp", self.output
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.output.read_bytes(), (landscape / "expected.bmp").read_bytes())

    def test_top_down_rows_and_pixel_offset(self):
        mark = self.mark.read_bytes()
        data = bytearray(mark[:54] + b"extra" + mark[66:78] + mark[54:66])
        struct.pack_into("<I", data, 2, len(data))
        struct.pack_into("<I", data, 10, 59)
        struct.pack_into("<i", data, 22, -2)
        struct.pack_into("<I", data, 34, 0)
        top_down = self.directory / "top-down.bmp"
        top_down.write_bytes(data)

        result = self.run_program(self.original, top_down, self.output)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.output.read_bytes(), self.expected)

    def test_rows_without_padding(self):
        data = bytearray(self.mark.read_bytes())
        struct.pack_into("<I", data, 18, 4)
        unpadded = self.directory / "unpadded.bmp"
        unpadded.write_bytes(data)

        result = self.run_program(unpadded, unpadded, self.output)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.output.read_bytes(), data)

    def test_dimension_mismatch(self):
        data = bytearray(self.mark.read_bytes())
        struct.pack_into("<I", data, 18, 4)
        wider = self.directory / "wider.bmp"
        wider.write_bytes(data)

        self.assert_error(
            self.run_program(self.original, wider, self.output), "matching dimensions"
        )
        self.assertFalse(self.output.exists())

    def test_invalid_bmp(self):
        data = self.mark.read_bytes()
        invalid = self.directory / "invalid.bmp"
        cases = [
            (data[:20], "Incomplete BMP header"),
            (b"XX" + data[2:], "Invalid BMP signature"),
            (data[:28] + b"\x20\x00" + data[30:], "uncompressed 24-bit BMP"),
            (data[:30] + b"\x01" + data[31:], "uncompressed 24-bit BMP"),
            (data[:10] + b"\x01\x00\x00\x00" + data[14:], "pixel offset"),
            (data[:-1], "incomplete pixel data"),
        ]
        for contents, message in cases:
            with self.subTest(message=message):
                invalid.write_bytes(contents)
                self.assert_error(self.run_program(self.original, invalid, self.output), message)
        self.assertFalse(self.output.exists())

    def test_argument_and_path_errors(self):
        self.assert_error(self.run_program(), "Usage:")
        self.assert_error(
            self.run_program(self.original, self.output, self.mark), "for reading"
        )
        self.assert_error(
            self.run_program(self.original, self.mark, self.output / "out.bmp"), "for writing"
        )
        local_original = self.directory / "original.bmp"
        data = self.original.read_bytes()
        local_original.write_bytes(data)
        self.assert_error(
            self.run_program(local_original, self.mark, local_original), "different from both"
        )
        self.assertEqual(local_original.read_bytes(), data)

    def test_failed_save_cleans_up_and_can_be_retried(self):
        self.output.mkdir()
        result = self.run_program(self.original, self.mark, self.output)
        self.assertNotEqual(result.returncode, 0)
        self.assertTrue(self.output.is_dir())
        self.assertEqual(list(self.directory.iterdir()), [self.output])

        self.output.rmdir()
        self.output.write_bytes(b"old result")
        result = self.run_program(self.original, self.mark, self.output)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.output.read_bytes(), self.expected)


if __name__ == "__main__":
    unittest.main()
