#pragma once

namespace n3d {

int info_command(int argc, char** argv);
int extract_command(int argc, char** argv);
int verify_command(int argc, char** argv);
int build_command(int argc, char** argv);

void print_help();

}  // namespace n3d
