#include "n3dstool/writer.h"

#include <yaml.h>

#include <cstdio>
#include <cstring>
#include <map>
#include <string>

namespace n3d {

namespace {

void collect_scalars(yaml_document_t* document, yaml_node_t* node,
                     std::map<std::string, std::string>& values) {
  if (node == nullptr) return;
  if (node->type == YAML_MAPPING_NODE) {
    for (yaml_node_pair_t* pair = node->data.mapping.pairs.start;
         pair < node->data.mapping.pairs.top; ++pair) {
      yaml_node_t* key = yaml_document_get_node(document, pair->key);
      yaml_node_t* value = yaml_document_get_node(document, pair->value);
      if (key == nullptr || value == nullptr) continue;
      if (key->type == YAML_SCALAR_NODE && value->type == YAML_SCALAR_NODE) {
        values[reinterpret_cast<const char*>(key->data.scalar.value)] =
            reinterpret_cast<const char*>(value->data.scalar.value);
      } else {
        collect_scalars(document, value, values);
      }
    }
  } else if (node->type == YAML_SEQUENCE_NODE) {
    for (yaml_node_item_t* item = node->data.sequence.items.start;
         item < node->data.sequence.items.top; ++item) {
      collect_scalars(document, yaml_document_get_node(document, *item), values);
    }
  }
}

uint64_t parse_number(const std::string& text) {
  try {
    size_t used = 0;
    const uint64_t value = std::stoull(text, &used, 0);
    if (used == 0) fail("invalid RSF number '" + text + "'");
    return value;
  } catch (const std::exception&) {
    fail("invalid RSF number '" + text + "'");
  }
  return 0;
}

}  // namespace

RsfSettings parse_rsf(const std::string& path) {
  FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) fail("cannot open RSF '" + path + "'");

  yaml_parser_t parser;
  yaml_parser_initialize(&parser);
  yaml_parser_set_input_file(&parser, file);
  yaml_document_t document;
  if (!yaml_parser_load(&parser, &document)) {
    yaml_parser_delete(&parser);
    std::fclose(file);
    fail("failed to parse RSF '" + path + "'");
  }

  std::map<std::string, std::string> values;
  collect_scalars(&document, yaml_document_get_root_node(&document), values);
  yaml_document_delete(&document);
  yaml_parser_delete(&parser);
  std::fclose(file);

  auto get = [&](const char* key) -> std::string {
    const auto it = values.find(key);
    return it == values.end() ? std::string() : it->second;
  };

  RsfSettings settings;
  settings.valid = true;
  if (!get("TitleId").empty()) settings.title_id = parse_number(get("TitleId"));
  if (!get("TitleVersion").empty()) {
    settings.title_version = static_cast<uint16_t>(parse_number(get("TitleVersion")) & 0xFFFF);
  }
  if (!get("CompanyCode").empty()) settings.maker_code = get("CompanyCode");
  if (!get("ProductCode").empty()) settings.product_code = get("ProductCode");
  if (!get("SaveDataSize").empty()) settings.savedata_size = parse_number(get("SaveDataSize"));
  if (!get("StackSize").empty()) {
    settings.stack_size = static_cast<uint32_t>(parse_number(get("StackSize")));
  }
  const std::string use_on_sd = get("UseOnSD");
  settings.use_on_sd = use_on_sd == "true" || use_on_sd == "1" || use_on_sd == "True";

  const std::string content_type = get("ContentType");
  if (content_type == "Application") settings.content_type = NcchContentApplication;
  else if (content_type == "SystemUpdate") settings.content_type = NcchContentSystemUpdate;
  else if (content_type == "Manual") settings.content_type = NcchContentManual;
  else if (content_type == "Child" || content_type == "DlpChild")
    settings.content_type = NcchContentChild;
  else if (content_type == "Trial") settings.content_type = NcchContentTrial;
  else if (content_type == "ExtendedSystemUpdate")
    settings.content_type = NcchContentExtendedSystemUpdate;

  return settings;
}

}  // namespace n3d
