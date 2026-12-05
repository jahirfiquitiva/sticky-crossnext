// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "HaClient.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>

#include "../../util/PluginHttp.h"

namespace ha {
namespace {

constexpr char kTag[] = "HOMEASSISTANT";
constexpr size_t kMaxResponse = 48 * 1024;

// We ask Home Assistant to render a template instead of reading `/api/states`,
// because the full state list of a large home does not fit in memory, and the
// REST API has no other way to list a group's members. Each entity becomes one
// line in the format parseEntities() reads.
constexpr char kRowMacro[] =
    "{%- macro row(s) -%}"
    "{{ s.entity_id }}|{{ s.name|replace('|','/') }}|{{ s.state }}|"
    "{{ s.attributes.brightness if s.attributes.brightness is number else -1 }}|"
    "{{ 1 if (s.attributes.supported_color_modes|default([],true)|reject('eq','onoff')|list|length) > 0 else 0 }}|"
    "{{ s.attributes.entity_id|join(',') if s.attributes.entity_id is defined and s.attributes.entity_id is not string "
    "else '' }}{{ \"\\n\" }}"
    "{%- endmacro -%}";

constexpr char kAllTemplate[] =
    "{%- for s in states if s.domain in ['light','switch','group'] -%}{{ row(s) }}{%- endfor -%}";

constexpr char kSelectedTemplate[] =
    "{%- for s in states if s.entity_id in ids -%}{{ row(s) }}"
    "{%- if s.attributes.entity_id is defined and s.attributes.entity_id is not string -%}"
    "{%- for m in states if m.entity_id in s.attributes.entity_id -%}{{ row(m) }}{%- endfor -%}"
    "{%- endif -%}{%- endfor -%}";

Result post(const Config& config, const std::string& path, const std::string& body, String& response) {
  const pluginhttp::Headers headers = {{"Authorization", "Bearer " + config.token},
                                       {"Content-Type", "application/json"}};
  const int status = pluginhttp::request(nullptr, config.url + path, "POST", body, headers, response, kMaxResponse);
  if (status >= 200 && status < 300) return Result::Ok;
  LOG_ERR(kTag, "POST %s failed: %d", path.c_str(), status);
  if (status < 0) return Result::Unreachable;
  if (status == 401 || status == 403) return Result::Unauthorized;
  return Result::Failed;
}

Result render(const Config& config, const std::string& templateText, std::vector<Entity>& out) {
  JsonDocument doc;
  doc["template"] = templateText;
  std::string body;
  serializeJson(doc, body);
  String response;
  const Result result = post(config, "/api/template", body, response);
  if (result != Result::Ok) return result;
  // An empty answer is a home with nothing to show, which the screens explain.
  parseEntities(response.c_str(), out);
  return Result::Ok;
}

}  // namespace

ConfigResult loadConfig(Config& out) {
  if (!Storage.exists(kConfigPath)) return ConfigResult::Missing;
  JsonDocument doc;
  if (deserializeJson(doc, Storage.readFile(kConfigPath)) != DeserializationError::Ok) return ConfigResult::Invalid;
  out.url = doc["url"] | "";
  out.token = doc["token"] | "";
  while (!out.url.empty() && out.url.back() == '/') out.url.pop_back();
  const bool http = out.url.rfind("http://", 0) == 0 || out.url.rfind("https://", 0) == 0;
  return http && !out.token.empty() ? ConfigResult::Ok : ConfigResult::Invalid;
}

void loadSelected(std::vector<std::string>& out) {
  parseSelected(Storage.exists(kSelectedPath) ? Storage.readFile(kSelectedPath).c_str() : "", out);
}

bool saveSelected(const std::vector<std::string>& selected) {
  return Storage.writeFile(kSelectedPath, String(serializeSelected(selected).c_str()));
}

Result fetchAll(const Config& config, std::vector<Entity>& out) {
  return render(config, std::string(kRowMacro) + kAllTemplate, out);
}

Result fetchSelected(const Config& config, const std::vector<std::string>& selected, std::vector<Entity>& out) {
  // parseSelected() only keeps valid entity ids, so none of them can close the quotes.
  std::string ids = "{%- set ids = [";
  for (size_t n = 0; n < selected.size(); ++n) ids += (n ? ",'" : "'") + selected[n] + "'";
  ids += "] -%}";
  return render(config, std::string(kRowMacro) + ids + kSelectedTemplate, out);
}

Result send(const Config& config, const ServiceCall& call) {
  String response;
  return post(config, call.path, call.body, response);
}

}  // namespace ha
