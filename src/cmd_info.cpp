#include "n3dstool/commands.h"

#include <cstdio>
#include <string>
#include <vector>

#include "n3dstool/reader.h"

namespace n3d {

namespace {

void print_info_help() {
  std::printf(
      "Usage: 3dstool info -i <input> [options]\n"
      "\n"
      "Options:\n"
      "  -i, --input <file>    Input file (required)\n"
      "      --type <type>     Force type: ncsd, ncch, cia, tmd, tik, firm, exefs, romfs\n"
      "  -v, --verbose         Verbose output\n"
      "  -y, --verify          Verify hashes after printing information\n"
      "  -d, --dev             Use development keys (accepted for compatibility)\n"
      "      --titlekey <hex>  Ticket title key (accepted for compatibility)\n"
      "      --seeddb <file>   Seed database (accepted for compatibility)\n"
      "      --seed <hex>      NCCH seed (accepted for compatibility)\n"
      "  -h, --help            Show this help\n");
}

std::vector<OptSpec> info_specs() {
  return {
      {{"-i", "--input"}, true, "input"},
      {{"--type"}, true, "type"},
      {{"-v", "--verbose"}, false, "verbose"},
      {{"-y", "--verify"}, false, "verify"},
      {{"-d", "--dev"}, false, "dev"},
      {{"--titlekey"}, true, "titlekey"},
      {{"--seeddb"}, true, "seeddb"},
      {{"--seed"}, true, "seed"},
      {{"-h", "--help"}, false, "help"},
  };
}

}  // namespace

void info_file(const InfoOptions& opts) {
  const Format format = detect_format(opts.input, opts.type);
  auto source = std::make_shared<FileSource>(opts.input);
  switch (format) {
    case Format::Ncsd: {
      NcsdView view;
      view.load(source, 0);
      print_ncsd_info(view, opts.verbose);
      if (opts.verify) verify_ncsd(view, opts.verbose);
      break;
    }
    case Format::Ncch: {
      NcchView view;
      view.load(source, 0);
      if (!view.valid) fail("not an NCCH image");
      print_ncch_info(view, opts.verbose);
      if (opts.verify) verify_ncch(view, opts.verbose);
      break;
    }
    case Format::Cia: {
      CiaView view;
      view.load(source, 0);
      print_cia_info(view, opts.verbose);
      if (opts.verify) verify_cia(view, opts.verbose);
      break;
    }
    case Format::Tmd: {
      TmdView view;
      view.load(source, 0);
      print_tmd_info(view, opts.verbose);
      break;
    }
    case Format::Tik: {
      TikView view;
      view.load(source, 0);
      print_tik_info(view, opts.verbose);
      break;
    }
    case Format::Firm: {
      FirmView view;
      view.load(source, 0);
      print_firm_info(view, opts.verbose);
      break;
    }
    case Format::Exefs: {
      ExeFsView view;
      view.load(source, 0, source->size());
      print_exefs_info(view, opts.verbose);
      break;
    }
    case Format::Romfs: {
      RomFsView view;
      view.load(source, 0, source->size());
      print_romfs_info(view, opts.verbose);
      break;
    }
    default:
      fail("could not detect the input format; pass --type");
  }
}

int info_command(int argc, char** argv) {
  const Args args = Args::parse(argc, argv, info_specs());
  if (args.has("help")) {
    print_info_help();
    return 0;
  }
  if (!args.has("input")) {
    print_info_help();
    fail("missing --input");
  }
  InfoOptions opts;
  opts.input = args.get("input");
  opts.type = args.get("type");
  opts.verbose = args.has("verbose");
  opts.verify = args.has("verify");
  opts.dev = args.has("dev");
  opts.title_key = args.get("titlekey");
  opts.seeddb = args.get("seeddb");
  opts.seed = args.get("seed");
  info_file(opts);
  return 0;
}

}  // namespace n3d
