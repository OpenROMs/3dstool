#include "n3dstool/commands.h"

#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

#include "n3dstool/reader.h"
#include "n3dstool/writer.h"

namespace n3d {

namespace {

void print_build_help() {
  std::printf(
      "Usage: 3dstool build (--ncch|--cxi|--cfa|--cci|--cia) -o <output> [options]\n"
      "\n"
      "Output format (choose one):\n"
      "      --ncch            Build an NCCH image (CXI/CFA depending on inputs)\n"
      "      --cxi             Alias for --ncch\n"
      "      --cfa             Build a CFA (simple content, RomFS only)\n"
      "      --cci             Build a CCI (NCSD) card image\n"
      "      --cia             Build a CIA title archive\n"
      "\n"
      "General options:\n"
      "  -o, --output <file>   Output file (required)\n"
      "      --rsf <file>      Read a subset of a makerom RSF (YAML)\n"
      "      --target <t|d|p>  Key chain target (accepted for compatibility)\n"
      "      --no-sign         Do not sign headers with the test key\n"
      "  -v, --verbose         Verbose output\n"
      "  -h, --help            Show this help\n"
      "\n"
      "NCCH options:\n"
      "      --code <file>     Prebuilt .code binary\n"
      "      --elf <file>      ELF input (not implemented; use --code)\n"
      "      --exheader <file> Plaintext extended header\n"
      "      --logo <file>     Logo region\n"
      "      --plainrgn <file> Plain region\n"
      "      --romfs <file>    Raw RomFS (IVFC-wrapped or bare)\n"
      "      --romfsdir <dir>  Build RomFS from a directory\n"
      "      --banner <file>   Banner file (stored in ExeFS as 'banner')\n"
      "      --icon <file>     Icon file (stored in ExeFS as 'icon')\n"
      "      --exefslogo       Store the logo in ExeFS instead of the logo region\n"
      "      --maker <code>    Maker/company code (2 chars)\n"
      "      --product <code>  Product code (up to 16 chars)\n"
      "      --programid <hex> Program ID / content ID\n"
      "      --titleid <hex>   Title ID (alias for --programid in NCCH mode)\n"
      "      --version <v>     Title version as major.minor.micro\n"
      "      --content-type <t> app, system, manual, child, trial or extended\n"
      "\n"
      "CCI/CIA content options:\n"
      "  -i, --content <path:index[:id]>  Add an NCCH (repeatable)\n"
      "      --devcci          Build a debug CCI (accepted for compatibility)\n"
      "      --nomodtid        Do not rewrite NCCH title IDs in a CCI\n"
      "      --alignwr         Align the Card2 writable region\n"
      "\n"
      "CIA options:\n"
      "      --major <n>       Title major version (0-63)\n"
      "      --minor <n>       Title minor version (0-63)\n"
      "      --micro <n>       Title micro version (0-15)\n"
      "      --dver <n>        Data title version (0-4095)\n"
      "      --dlc             Build a DLC CIA\n"
      "      --rand            Use a random title key\n");
}

std::vector<OptSpec> build_specs() {
  return {
      {{"--ncch"}, false, "ncch"},
      {{"--cxi"}, false, "ncch"},
      {{"--cfa"}, false, "cfa"},
      {{"--cci"}, false, "cci"},
      {{"--cia"}, false, "cia"},
      {{"-o", "--output"}, true, "output"},
      {{"--rsf"}, true, "rsf"},
      {{"--target"}, true, "target"},
      {{"--no-sign"}, false, "no-sign"},
      {{"--sign"}, false, "sign"},
      {{"-v", "--verbose"}, false, "verbose"},
      {{"--code"}, true, "code"},
      {{"--elf"}, true, "elf"},
      {{"--exheader"}, true, "exheader"},
      {{"--logo"}, true, "logo"},
      {{"--plainrgn"}, true, "plainrgn"},
      {{"--romfs"}, true, "romfs"},
      {{"--romfsdir"}, true, "romfsdir"},
      {{"--banner"}, true, "banner"},
      {{"--icon"}, true, "icon"},
      {{"--exefslogo"}, false, "exefslogo"},
      {{"--desc"}, true, "desc"},
      {{"--maker"}, true, "maker"},
      {{"--product"}, true, "product"},
      {{"--programid"}, true, "programid"},
      {{"--titleid"}, true, "titleid"},
      {{"--version"}, true, "version"},
      {{"--content-type"}, true, "content-type"},
      {{"-i", "--content"}, true, "content"},
      {{"--devcci"}, false, "devcci"},
      {{"--nomodtid"}, false, "nomodtid"},
      {{"--alignwr"}, false, "alignwr"},
      {{"--major"}, true, "major"},
      {{"--minor"}, true, "minor"},
      {{"--micro"}, true, "micro"},
      {{"--dver"}, true, "dver"},
      {{"--dlc"}, false, "dlc"},
      {{"--rand"}, false, "rand"},
      {{"-h", "--help"}, false, "help"},
  };
}

bool is_number(const std::string& text) {
  if (text.empty()) return false;
  if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
    for (size_t i = 2; i < text.size(); ++i) {
      if (!std::isxdigit(static_cast<unsigned char>(text[i]))) return false;
    }
    return true;
  }
  for (char c : text) {
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  }
  return true;
}

uint64_t parse_u64(const std::string& text) {
  std::string value = text;
  int base = 10;
  if (value.size() > 2 && value[0] == '0' && (value[1] == 'x' || value[1] == 'X')) {
    value = value.substr(2);
    base = 16;
  }
  try {
    return std::stoull(value, nullptr, base);
  } catch (const std::exception&) {
    fail("invalid number '" + text + "'");
  }
  return 0;
}

uint64_t parse_id(const std::string& text) {
  std::string value = text;
  if (value.size() > 2 && value[0] == '0' && (value[1] == 'x' || value[1] == 'X')) {
    value = value.substr(2);
  }
  try {
    return std::stoull(value, nullptr, 16);
  } catch (const std::exception&) {
    fail("invalid hex ID '" + text + "'");
  }
  return 0;
}

uint16_t parse_version(const std::string& text) {
  int parts[3] = {0, 0, 0};
  size_t start = 0;
  for (int i = 0; i < 3 && start <= text.size(); ++i) {
    const size_t dot = text.find('.', start);
    const std::string part =
        dot == std::string::npos ? text.substr(start) : text.substr(start, dot - start);
    if (!part.empty()) parts[i] = static_cast<int>(parse_u64(part));
    if (dot == std::string::npos) break;
    start = dot + 1;
  }
  return static_cast<uint16_t>(((parts[0] & 0x3F) << 10) | ((parts[1] & 0x3F) << 4) |
                               (parts[2] & 0xF));
}

uint8_t parse_content_type(const std::string& text) {
  if (text == "app" || text == "application") return NcchContentApplication;
  if (text == "system" || text == "update" || text == "systemupdate")
    return NcchContentSystemUpdate;
  if (text == "manual") return NcchContentManual;
  if (text == "child" || text == "dlc") return NcchContentChild;
  if (text == "trial" || text == "demo") return NcchContentTrial;
  if (text == "extended") return NcchContentExtendedSystemUpdate;
  fail("unknown content type '" + text + "'");
}

struct ParsedContent {
  std::string path;
  int index = 0;
  uint32_t id = 0;
};

ParsedContent parse_content(const std::string& text) {
  const size_t last = text.rfind(':');
  if (last == std::string::npos) fail("expected <path:index[:id]>");
  const std::string last_field = text.substr(last + 1);
  const std::string rest = text.substr(0, last);
  ParsedContent content;
  if (!is_number(last_field)) fail("content index/id must be numeric in '" + text + "'");
  const size_t second = rest.rfind(':');
  if (second != std::string::npos && is_number(rest.substr(second + 1))) {
    content.path = rest.substr(0, second);
    content.index = static_cast<int>(parse_u64(rest.substr(second + 1)));
    content.id = static_cast<uint32_t>(parse_id(last_field));
  } else {
    content.path = rest;
    content.index = static_cast<int>(parse_u64(last_field));
  }
  if (content.path.empty()) fail("empty content path in '" + text + "'");
  return content;
}

Bytes optional_file(const Args& args, const std::string& name) {
  if (!args.has(name)) return {};
  return read_file(args.get(name));
}

}  // namespace

int build_command(int argc, char** argv) {
  const Args args = Args::parse(argc, argv, build_specs());
  if (args.has("help")) {
    print_build_help();
    return 0;
  }
  if (!args.has("output")) {
    print_build_help();
    fail("missing --output");
  }
  const std::string output = args.get("output");
  RsfSettings rsf;
  if (args.has("rsf")) rsf = parse_rsf(args.get("rsf"));

  if (args.has("ncch") || args.has("cfa")) {
    NcchBuildOptions opts;
    opts.cfa = args.has("cfa");
    opts.exefs_logo = args.has("exefslogo");
    opts.sign = !args.has("no-sign");
    opts.code = optional_file(args, "code");
    if (args.has("elf")) {
      fail("ELF conversion is not implemented; pass a prebuilt .code binary with --code");
    }
    opts.exheader = optional_file(args, "exheader");
    opts.logo = optional_file(args, "logo");
    opts.plain_region = optional_file(args, "plainrgn");
    opts.romfs = optional_file(args, "romfs");
    opts.banner = optional_file(args, "banner");
    opts.icon = optional_file(args, "icon");
    if (args.has("romfsdir")) {
      const RomFsBuildResult romfs = build_romfs_from_dir(args.get("romfsdir"));
      opts.romfs = romfs.data;
    }
    if (args.has("programid")) opts.program_id = parse_id(args.get("programid"));
    else if (args.has("titleid")) opts.program_id = parse_id(args.get("titleid"));
    else opts.program_id = rsf.title_id;
    if (args.has("maker")) opts.maker_code = args.get("maker");
    else if (!rsf.maker_code.empty()) opts.maker_code = rsf.maker_code;
    if (args.has("product")) opts.product_code = args.get("product");
    else if (!rsf.product_code.empty()) opts.product_code = rsf.product_code;
    if (args.has("version")) opts.version = parse_version(args.get("version"));
    else opts.version = rsf.title_version;
    if (args.has("content-type")) opts.content_type = parse_content_type(args.get("content-type"));
    else opts.content_type = rsf.content_type;
    if (rsf.stack_size != 0) opts.stack_size = rsf.stack_size;
    if (rsf.savedata_size != 0) opts.savedata_size = rsf.savedata_size;
    const Bytes image = build_ncch(opts);
    write_file(output, image);
    std::printf("wrote %s (%zu bytes)\n", output.c_str(), image.size());
    return 0;
  }

  if (args.has("cci")) {
    std::vector<CciContentInput> contents;
    for (const std::string& value : args.all("content")) {
      const ParsedContent parsed = parse_content(value);
      contents.push_back(CciContentInput{parsed.path, parsed.index});
    }
    if (contents.empty()) fail("CCI needs at least one --content <path:index>");
    const uint64_t title_id = args.has("titleid") ? parse_id(args.get("titleid")) : rsf.title_id;
    const Bytes image = build_cci(contents, title_id, args.has("nomodtid"), args.has("alignwr"),
                                  !args.has("no-sign"));
    write_file(output, image);
    std::printf("wrote %s (%zu bytes)\n", output.c_str(), image.size());
    return 0;
  }

  if (args.has("cia")) {
    CiaBuildOptions opts;
    for (const std::string& value : args.all("content")) {
      const ParsedContent parsed = parse_content(value);
      opts.contents.push_back(CiaContentInput{parsed.path, parsed.index, parsed.id});
    }
    if (opts.contents.empty()) fail("CIA needs at least one --content <path:index[:id]>");
    opts.title_id = args.has("titleid") ? parse_id(args.get("titleid")) : rsf.title_id;
    if (args.has("dver")) {
      opts.title_version = static_cast<uint16_t>(parse_u64(args.get("dver")) & 0xFFFF);
    } else if (args.has("major") || args.has("minor") || args.has("micro")) {
      const uint16_t major = args.has("major") ? static_cast<uint16_t>(parse_u64(args.get("major"))) : 0;
      const uint16_t minor = args.has("minor") ? static_cast<uint16_t>(parse_u64(args.get("minor"))) : 0;
      const uint16_t micro = args.has("micro") ? static_cast<uint16_t>(parse_u64(args.get("micro"))) : 0;
      opts.title_version = static_cast<uint16_t>(((major & 0x3F) << 10) |
                                                 ((minor & 0x3F) << 4) | (micro & 0xF));
    } else if (args.has("version")) {
      opts.title_version = parse_version(args.get("version"));
    } else {
      opts.title_version = rsf.title_version;
    }
    opts.dlc = args.has("dlc");
    opts.random_title_key = args.has("rand");
    opts.sign = !args.has("no-sign");
    const Bytes image = build_cia(opts);
    write_file(output, image);
    std::printf("wrote %s (%zu bytes)\n", output.c_str(), image.size());
    return 0;
  }

  print_build_help();
  fail("specify --ncch, --cfa, --cci or --cia");
}

}  // namespace n3d
