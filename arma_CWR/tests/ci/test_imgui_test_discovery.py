"""Check that imgui_discover_tests keeps each test argument whole.

Builds a tiny stand-in for a Dear ImGui Test Engine binary in a directory whose
name contains spaces, registers it through cmake/ImGuiTestDiscovery.cmake, runs
it with ctest and compares the argument list the program received. Needs cmake,
ctest, ninja and a C++ compiler on PATH; no engine build and no game data.
"""

from pathlib import Path
import subprocess
import tempfile
import unittest

MODULE = Path(__file__).resolve().parents[2] / "cmake" / "ImGuiTestDiscovery.cmake"

PROBE = r"""
#include <cstdio>
#include <cstring>

int main(int argc, char* argv[])
{
    if (argc > 1 && std::strcmp(argv[1], "--list-tests") == 0)
    {
#ifdef FAIL_LISTING
        return 1;
#else
        std::puts("suite/first");
        std::puts("suite/second");
        return 0;
#endif
    }
    for (int i = 1; i < argc; i++)
        std::printf("ARG<%s>\n", argv[i]);
    return 0;
}
"""

PROJECT = """
cmake_minimum_required(VERSION 3.25)
project(DiscoveryProbe CXX)
enable_testing()
include("{module}")
foreach(name IN ITEMS Listed Fallback)
    add_executable(${{name}} probe.cpp)
    imgui_discover_tests(${{name}}
        EXTRA_ARGS "${{CMAKE_CURRENT_BINARY_DIR}}/fixtures" "two words" "a$b(c)#d"
        PROPERTIES LABELS "label with spaces"
    )
endforeach()
target_compile_definitions(Fallback PRIVATE FAIL_LISTING)
"""


class ImGuiTestDiscoveryTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix="imgui discovery ")
        cls.addClassCleanup(cls.temp.cleanup)
        source = Path(cls.temp.name).resolve() / "source tree"
        cls.build = source / "build tree"
        source.mkdir()
        (source / "probe.cpp").write_text(PROBE, encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            PROJECT.format(module=MODULE.as_posix()), encoding="utf-8"
        )
        cls.run_tool("cmake", "-G", "Ninja", "-S", str(source), "-B", str(cls.build))
        cls.run_tool("cmake", "--build", str(cls.build))

    @staticmethod
    def run_tool(*command):
        result = subprocess.run(command, capture_output=True, text=True)
        output = result.stdout + result.stderr
        if result.returncode:
            raise AssertionError(f"Command failed: {command!r}\n{output}")
        return output

    def received_args(self, test_regex):
        output = self.run_tool(
            "ctest", "--test-dir", str(self.build), "-V", "--no-tests=error", "-R", test_regex
        )
        return [
            line.split("ARG<", 1)[1].removesuffix(">")
            for line in output.splitlines()
            if "ARG<" in line
        ]

    def expected_args(self):
        return [(self.build / "fixtures").as_posix(), "two words", "a$b(c)#d"]

    def test_discovered_test_gets_whole_arguments(self):
        self.assertEqual(
            self.received_args("^Listed - suite - first$"),
            [*self.expected_args(), "--filter", "^first$"],
        )

    def test_fallback_test_gets_whole_arguments(self):
        self.assertEqual(self.received_args("^Fallback$"), self.expected_args())

    def test_property_value_with_spaces_stays_whole(self):
        output = self.run_tool("ctest", "--test-dir", str(self.build), "--print-labels")
        self.assertIn("label with spaces", output)


if __name__ == "__main__":
    unittest.main()
