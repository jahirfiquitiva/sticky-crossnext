// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

#include "HaClient.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>

#include <functional>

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

constexpr char kPlayersTemplate[] = "{%- for s in states.media_player -%}{{ row(s) }}{%- endfor -%}";

// One value per line in the order parsePlayer() reads, because titles can include any separator.
constexpr char kPlayerTemplate[] =
    "{%- macro line(v) -%}{{ v|default('',true)|replace(\"\\n\",' ') }}{{ \"\\n\" }}{%- endmacro -%}"
    "{%- set s = states[id] -%}{%- if s -%}{%- set a = s.attributes -%}"
    "{{ line(s.state) }}{{ line(a.supported_features|default(0,true)|int) }}"
    "{{ line((a.volume_level*100)|round|int|string if a.volume_level is number else '-1') }}"
    "{{ line(s.name) }}{{ line(a.media_title) }}{{ line(a.media_artist) }}{{ line(a.source) }}"
    "{%- for o in a.source_list|default([],true) -%}{{ line(o) }}{%- endfor -%}{%- endif -%}";

// `timeoutMs` 0 keeps the transport's own limit.
Result post(const Config& config, const std::string& path, const std::string& body, String& response,
            const uint32_t timeoutMs = 0) {
  const pluginhttp::Headers headers = {{"Authorization", "Bearer " + config.token},
                                       {"Content-Type", "application/json"}};
  const uint32_t startMs = millis();
  std::function<bool()> shouldAbort;
  if (timeoutMs > 0) shouldAbort = [startMs, timeoutMs] { return millis() - startMs >= timeoutMs; };
  const int status = pluginhttp::request(nullptr, config.url + path, "POST", body, headers, response, kMaxResponse,
                                         nullptr, shouldAbort);
  if (status >= 200 && status < 300) return Result::Ok;
  LOG_ERR(kTag, "POST %s failed: %d", path.c_str(), status);
  if (status < 0) return Result::Unreachable;
  if (status == 401 || status == 403) return Result::Unauthorized;
  return Result::Failed;
}

Result renderText(const Config& config, const std::string& templateText, String& response,
                  const uint32_t timeoutMs = 0) {
  JsonDocument doc;
  doc["template"] = templateText;
  std::string body;
  serializeJson(doc, body);
  return post(config, "/api/template", body, response, timeoutMs);
}

Result render(const Config& config, const std::string& templateText, std::vector<Entity>& out) {
  String response;
  const Result result = renderText(config, templateText, response);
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

std::string loadPlayerId() {
  std::vector<std::string> ids;
  parseSelected(Storage.exists(kPlayerPath) ? Storage.readFile(kPlayerPath).c_str() : "", ids);
  return ids.empty() || ids[0].rfind("media_player.", 0) != 0 ? "" : ids[0];
}

bool savePlayerId(const std::string& id) {
  return Storage.writeFile(kPlayerPath, String(serializeSelected({id}).c_str()));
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

Result fetchPlayers(const Config& config, std::vector<Entity>& out) {
  return render(config, std::string(kRowMacro) + kPlayersTemplate, out);
}

Result fetchPlayer(const Config& config, const std::string& id, Player& out, const uint32_t timeoutMs) {
  // loadPlayerId() and parseEntities() only keep valid entity ids, so the quotes stay closed.
  String response;
  const Result result = renderText(config, "{%- set id = '" + id + "' -%}" + kPlayerTemplate, response, timeoutMs);
  if (result != Result::Ok) return result;
  if (!parsePlayer(response.c_str(), out)) out.name = id;
  return Result::Ok;
}

Result send(const Config& config, const ServiceCall& call) {
  String response;
  return post(config, call.path, call.body, response);
}

}  // namespace ha
