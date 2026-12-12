#include <cstdio>
#include <cstring>
#include <string>

#include "n3dstool/commands.h"

namespace n3d {

void print_help() {
  std::printf(
      "3dstool 0.1.0 - unified Nintendo 3DS format tool\n"
      "\n"
      "Usage: 3dstool <command> [options]\n"
      "\n"
      "Commands:\n"
      "  info      Show file information\n"
      "  extract   Extract files and unpack containers\n"
      "  verify    Verify hashes and signatures\n"
      "  build     Create NCCH, CCI or CIA images\n"
      "\n"
      "Run '3dstool <command> --help' for command-specific options.\n");
}

}  // namespace n3d

int main(int argc, char** argv) {
  if (argc < 2) {
    n3d::print_help();
    return 1;
  }
  const std::string command = argv[1];
  if (command == "-h" || command == "--help" || command == "help") {
    n3d::print_help();
    return 0;
  }
  if (command == "-v" || command == "--version" || command == "version") {
    std::printf("3dstool 0.1.0\n");
    return 0;
  }
  try {
    if (command == "info") return n3d::info_command(argc - 1, argv + 1);
    if (command == "extract") return n3d::extract_command(argc - 1, argv + 1);
    if (command == "verify") return n3d::verify_command(argc - 1, argv + 1);
    if (command == "build") return n3d::build_command(argc - 1, argv + 1);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
  }
  std::fprintf(stderr, "error: unknown command '%s'\n", command.c_str());
  n3d::print_help();
  return 1;
}
