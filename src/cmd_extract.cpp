#include "n3dstool/commands.h"

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "n3dstool/reader.h"

namespace n3d {

namespace {

void print_extract_help() {
  std::printf(
      "Usage: 3dstool extract -i <input> -o <output-dir> [options]\n"
      "\n"
      "Options:\n"
      "  -i, --input <file>    Input file (required)\n"
      "  -o, --output <dir>    Output directory (required)\n"
      "      --type <type>     Force type: ncsd, ncch, cia, tmd, tik, firm, exefs, romfs\n"
      "  -p, --plain           Do not decrypt (kept for compatibility)\n"
      "  -r, --raw             Keep raw sections, do not unpack ExeFS/RomFS\n"
      "  -n, --ncch <index>    Only extract this NCCH partition/content index\n"
      "      --footer <file>   Write the CIA footer to this file\n"
      "  -v, --verbose         Verbose output\n"
      "  -h, --help            Show this help\n");
}

std::vector<OptSpec> extract_specs() {
  return {
      {{"-i", "--input"}, true, "input"},
      {{"-o", "--output"}, true, "output"},
      {{"--type"}, true, "type"},
      {{"-p", "--plain"}, false, "plain"},
      {{"-r", "--raw"}, false, "raw"},
      {{"-n", "--ncch"}, true, "ncch"},
      {{"--footer"}, true, "footer"},
      {{"-v", "--verbose"}, false, "verbose"},
      {{"-h", "--help"}, false, "help"},
  };
}

}  // namespace

void extract_file(const ExtractOptions& opts) {
  const Format format = detect_format(opts.input, opts.type);
  auto source = std::make_shared<FileSource>(opts.input);
  switch (format) {
    case Format::Ncsd: {
      NcsdView view;
      view.load(source, 0);
      extract_ncsd(view, opts);
      break;
    }
    case Format::Ncch: {
      NcchView view;
      view.load(source, 0);
      if (!view.valid) fail("not an NCCH image");
      extract_ncch(view, opts);
      break;
    }
    case Format::Cia: {
      CiaView view;
      view.load(source, 0);
      extract_cia(view, opts);
      break;
    }
    case Format::Exefs: {
      ExeFsView view;
      view.load(source, 0, source->size());
      extract_exefs(view, opts);
      break;
    }
    case Format::Romfs: {
      RomFsView view;
      view.load(source, 0, source->size());
      extract_romfs(view, opts);
      break;
    }
    case Format::Firm: {
      FirmView view;
      view.load(source, 0);
      extract_firm(view, opts);
      break;
    }
    case Format::Tmd:
    case Format::Tik: {
      std::filesystem::create_directories(opts.output);
      const std::string name = format == Format::Tmd ? "tmd.bin" : "tik.bin";
      write_file((std::filesystem::path(opts.output) / name).string(),
                 source->read(0, source->size()));
      break;
    }
    default:
      fail("extraction is not supported for this input type");
  }
}

int extract_command(int argc, char** argv) {
  const Args args = Args::parse(argc, argv, extract_specs());
  if (args.has("help")) {
    print_extract_help();
    return 0;
  }
  if (!args.has("input") || !args.has("output")) {
    print_extract_help();
    fail("missing --input or --output");
  }
  ExtractOptions opts;
  opts.input = args.get("input");
  opts.output = args.get("output");
  opts.type = args.get("type");
  opts.plain = args.has("plain");
  opts.raw = args.has("raw");
  opts.verbose = args.has("verbose");
  opts.footer = args.get("footer");
  if (args.has("ncch")) opts.ncch_index = std::stoi(args.get("ncch"));
  extract_file(opts);
  return 0;
}

}  // namespace n3d
