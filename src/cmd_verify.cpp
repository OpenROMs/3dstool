#include "n3dstool/commands.h"

#include <cstdio>
#include <string>
#include <vector>

#include "n3dstool/reader.h"

namespace n3d {

namespace {

void print_verify_help() {
  std::printf(
      "Usage: 3dstool verify -i <input> [options]\n"
      "\n"
      "Options:\n"
      "  -i, --input <file>    Input file (required)\n"
      "      --type <type>     Force type: ncsd, ncch, cia, tmd, tik, firm, exefs, romfs\n"
      "  -v, --verbose         Verbose output\n"
      "  -h, --help            Show this help\n"
      "\n"
      "Signatures are checked against the embedded 3dstool test key. Files\n"
      "signed by Nintendo or by an unknown key are reported as skipped.\n");
}

std::vector<OptSpec> verify_specs() {
  return {
      {{"-i", "--input"}, true, "input"},
      {{"--type"}, true, "type"},
      {{"-v", "--verbose"}, false, "verbose"},
      {{"-h", "--help"}, false, "help"},
  };
}

}  // namespace

int verify_file(const VerifyOptions& opts) {
  const Format format = detect_format(opts.input, opts.type);
  auto source = std::make_shared<FileSource>(opts.input);
  int failures = 0;
  switch (format) {
    case Format::Ncsd: {
      NcsdView view;
      view.load(source, 0);
      failures = verify_ncsd(view, opts.verbose);
      break;
    }
    case Format::Ncch: {
      NcchView view;
      view.load(source, 0);
      if (!view.valid) fail("not an NCCH image");
      failures = verify_ncch(view, opts.verbose);
      break;
    }
    case Format::Cia: {
      CiaView view;
      view.load(source, 0);
      failures = verify_cia(view, opts.verbose);
      break;
    }
    case Format::Exefs: {
      ExeFsView view;
      view.load(source, 0, source->size());
      failures = verify_exefs(view, opts.verbose);
      break;
    }
    case Format::Romfs: {
      RomFsView view;
      view.load(source, 0, source->size());
      failures = verify_romfs_ivfc(view, opts.verbose);
      break;
    }
    case Format::Firm: {
      FirmView view;
      view.load(source, 0);
      failures = verify_firm(view, opts.verbose);
      break;
    }
    case Format::Tmd: {
      TmdView view;
      view.load(source, 0);
      failures = verify_tmd(view) ? 0 : 1;
      break;
    }
    case Format::Tik: {
      TikView view;
      view.load(source, 0);
      failures = verify_tik(view) ? 0 : 1;
      break;
    }
    default:
      fail("verification is not supported for this input type");
  }
  if (failures == 0) {
    std::printf("verification passed\n");
    return 0;
  }
  std::printf("verification failed: %d problem(s)\n", failures);
  return 1;
}

int verify_command(int argc, char** argv) {
  const Args args = Args::parse(argc, argv, verify_specs());
  if (args.has("help")) {
    print_verify_help();
    return 0;
  }
  if (!args.has("input")) {
    print_verify_help();
    fail("missing --input");
  }
  VerifyOptions opts;
  opts.input = args.get("input");
  opts.type = args.get("type");
  opts.verbose = args.has("verbose");
  return verify_file(opts);
}

}  // namespace n3d
