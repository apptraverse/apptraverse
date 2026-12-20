#include "wire.h"
#include <algorithm>
#include <charconv>
#include <tuple>

namespace update_lab {
std::string ExeId(std::string const& platform, unsigned version) {
  return "executable/" + platform + "/" + std::to_string(version);
}
std::string DeltaId(unsigned from, unsigned to, std::string const& locale) {
  auto id = "delta/" + std::to_string(from) + "/" + std::to_string(to);
  return locale.empty() ? id : id + "/" + locale;
}
bool ForwardDeliveryId(std::string_view id) {
  if (!id.starts_with("delta/")) return true;
  id.remove_prefix(6);
  auto slash = id.find('/');
  if (slash == id.npos) return false;
  auto base = id.substr(0, slash);
  id.remove_prefix(slash + 1);
  auto target = id.substr(0, id.find('/'));
  unsigned from{}, to{};
  auto a = std::from_chars(base.data(), base.data() + base.size(), from);
  auto b = std::from_chars(target.data(), target.data() + target.size(), to);
  return a.ec == std::errc{} && a.ptr == base.data() + base.size() &&
         b.ec == std::errc{} && b.ptr == target.data() + target.size() && from < to;
}
std::string TextureId(unsigned release, std::string_view preset) {
  return "texture/" + std::to_string(release) + "/" + std::string{preset};
}
bool ValidTextureComponent(std::string_view component, std::string_view preset) {
  if (!ValidAppId(preset) || !component.starts_with("texture/")) return false;
  component.remove_prefix(8);
  auto slash = component.find('/');
  if (slash == component.npos || component.substr(slash + 1) != preset) return false;
  auto release = component.substr(0, slash);
  unsigned value{};
  auto parsed = std::from_chars(release.data(), release.data() + release.size(), value);
  return parsed.ec == std::errc{} && parsed.ptr == release.data() + release.size() &&
         value != kLatest && component.substr(0, slash) == std::to_string(value);
}
std::string TextureDeltaId(unsigned from, unsigned to, std::string const& preset) {
  return DeltaId(from, to, "texture/" + preset);
}
unsigned TextureQualityLimit(TextureQuality quality) {
  switch (quality) {
    case TextureQuality::Auto: return UINT32_MAX;
    case TextureQuality::Low: return 96;
    case TextureQuality::Medium: return 160;
    case TextureQuality::High: return 240;
  }
  return 0;
}
TextureFormat TextureOutputFormat(DeviceProfile const& profile) {
  return std::find(profile.formats.begin(), profile.formats.end(), TextureFormat::Bc1Srgb) != profile.formats.end()
      ? TextureFormat::Bc1Srgb : TextureFormat::Rgba8Srgb;
}
TextureSelection const* FindTexturePreset(std::vector<TextureSelection> const& choices,
                                          DeviceProfile const& profile, std::string_view requested) {
  auto limit = std::min(profile.max_texture_size, TextureQualityLimit(profile.quality));
  if (!limit) return nullptr;
  TextureSelection const* selected = nullptr;
  auto rank = [&](TextureSelection const& texture) {
    auto prepared = texture.format != TextureFormat::Jpeg;
    // When the device leaves preparation to the publisher, a compatible
    // ready-to-use variant takes priority. Otherwise maximize effective detail.
    return std::tuple{profile.prefer_prepared && prepared, std::min(texture.resolution, limit),
                      UINT32_MAX - texture.resolution, !prepared};
  };
  for (auto const& candidate : choices) {
    if ((!requested.empty() && candidate.preset != requested) ||
        !candidate.resolution ||
        std::find(profile.formats.begin(), profile.formats.end(), candidate.format) == profile.formats.end() ||
        (candidate.format != TextureFormat::Jpeg && candidate.resolution > limit))
      continue;
    if (!selected || rank(candidate) > rank(*selected) ||
        (rank(candidate) == rank(*selected) && candidate.preset < selected->preset))
      selected = &candidate;
  }
  return selected;
}
Resource const* FindLanguage(Release const& release, std::string const& locale) {
  for (auto const& language : release.languages) if (language.locale == locale) return &language;
  return nullptr;
}
namespace {
TextureSelection const* FindTextureByName(Catalog const& catalog, unsigned release, std::string_view name) {
  auto presets = catalog.textures.find(release);
  if (presets == catalog.textures.end()) return nullptr;
  for (auto const& selection : presets->second)
    if (selection.preset == name) return &selection;
  return nullptr;
}
Chain ResolveTextureChain(Catalog const& catalog, ResolveRequest const& query, unsigned target,
                          TextureSelection const& choice) {
  Chain full{"", choice.component, choice.revision, {choice.component}};
  if (query.installed_texture == choice.component)
    return {"", choice.component, choice.revision, {}};
  auto from = FindTextureByName(catalog, query.current, choice.preset);
  if (!from || from->component != query.installed_texture) return full;
  Chain delta{from->component, choice.component, choice.revision, {}};
  for (unsigned r = query.current; r < target; ++r) {
    auto to = FindTextureByName(catalog, r + 1, choice.preset);
    if (!to) return full;
    if (to->component != from->component) {
      auto step = TextureDeltaId(r, r + 1, choice.preset);
      if (!FindComponent(catalog, step)) return full;
      delta.steps.push_back(std::move(step));
    }
    from = to;
  }
  return from->component == choice.component ? delta : full;
}
}
std::string Resolve(Catalog const& catalog, ResolveRequest const& q, UpdatePlan& output) {
  UpdatePlan plan{};
  plan.catalog_generation = catalog.generation;
  auto platform = catalog.platforms.find(q.platform);
  if (platform != catalog.platforms.end()) plan.available = platform->second;
  if (q.current != kLatest) std::erase_if(plan.available, [&](unsigned r) { return r < q.current; });
  std::sort(plan.available.begin(), plan.available.end());
  if (plan.available.empty()) return "No releases for " + q.platform;
  plan.intent = q.target;
  if (plan.intent.release == kLatest) plan.intent.release = plan.available.back();
  if (q.current != kLatest && plan.intent.release < q.current)
    return "Release rollback requires a retained local installation";
  auto target = FindRelease(catalog, plan.intent.release);
  if (!target || !std::binary_search(plan.available.begin(), plan.available.end(), target->id))
    return "Release unavailable for " + q.platform;
  switch (q.target.mode) {
    case InstallMode::Preferred: plan.executable = target->executable; break;
    case InstallMode::BrokenFixture: plan.executable = 2; break;
    case InstallMode::DataOnly: {
      auto compatible = catalog.compatible_executables.find(target->id);
      if (q.executable != target->executable && (compatible == catalog.compatible_executables.end() ||
          std::find(compatible->second.begin(), compatible->second.end(), q.executable) == compatible->second.end()))
        return "This release requires a different executable";
      plan.executable = q.executable;
      break;
    }
    default: return "Unknown update mode";
  }
  if (!FindLanguage(*target, plan.intent.language)) {
    if (q.current == target->id) return "Language unavailable";
    plan.intent.language = "en";
  }
  plan.image.release = *target;
  if (plan.intent.mode == InstallMode::DataOnly) plan.image.release.executable = plan.executable;
  auto current = FindRelease(catalog, q.current);
  if (!current && q.current != kLatest) return "Unknown installed release";
  auto base = q.has_current_supply ? current : nullptr;
  plan.supply = {base ? base->supply : "", target->supply, target->id, {}};
  if (!base) plan.supply.steps.push_back(target->supply);
  else for (unsigned r = current->id; r != target->id;) {
    unsigned next = r + 1;
    if (!FindRelease(catalog, next)) return "Missing intermediate release R" + std::to_string(next);
    plan.supply.steps.push_back(DeltaId(r, next));
    r = next;
  }

  for (auto const& language : target->languages) {
    if (language.full.empty()) continue;
    auto installed = q.installed.find(language.locale);
    if (installed == q.installed.end() && language.locale != plan.intent.language) continue;
    Chain chain{"", language.full, language.revision, {}};
    if (installed == q.installed.end() || installed->second > language.revision) {
      chain.steps.push_back(language.full);
    } else {
      unsigned revision = installed->second;
      chain.base = LanguageId(revision, language.locale);
      for (unsigned r = revision; r != language.revision;) {
        unsigned next = r + 1;
        auto release = FindRelease(catalog, next);
        auto resource = release ? FindLanguage(*release, language.locale) : nullptr;
        if (!resource) return "Missing resource history: " + language.locale;
        if (resource->revision != revision) {
          chain.steps.push_back(DeltaId(revision, resource->revision, language.locale));
          revision = resource->revision;
        }
        r = next;
      }
    }
    plan.image.resources[language.locale] = language.revision;
    plan.resources.push_back(std::move(chain));
  }

  if (auto presets = catalog.textures.find(target->id); presets != catalog.textures.end()) {
    auto choice = FindTexturePreset(presets->second, q.device, q.preset);
    if (!choice) return "No compatible texture preset for this device profile";
    plan.image.texture = *choice;
    plan.image.texture->target_resolution =
        std::min({choice->resolution, q.device.max_texture_size, TextureQualityLimit(q.device.quality)});
    plan.image.texture->target_format = TextureOutputFormat(q.device);
    plan.texture = ResolveTextureChain(catalog, q, target->id, *choice);
  } else if (!q.preset.empty()) {
    return "Requested texture preset is unavailable for this release";
  }

  if (plan.executable != q.executable) plan.executable_id = ExeId(q.platform, plan.executable);
  auto ids = plan.supply.steps;
  for (auto const& chain : plan.resources) ids.insert(ids.end(), chain.steps.begin(), chain.steps.end());
  if (plan.texture) ids.insert(ids.end(), plan.texture->steps.begin(), plan.texture->steps.end());
  if (!plan.executable_id.empty()) ids.push_back(plan.executable_id);
  for (auto const& id : ids) {
    auto file = FindComponent(catalog, id);
    if (!file) return "Missing component in update chain: " + id;
    auto cached = q.received.find(id);
    auto received = cached == q.received.end() ? 0 : std::min(cached->second, file->size);
    plan.bytes += file->size;
    plan.remaining += file->size - received;
    plan.files.push_back({id, file->size, {}});
  }
  output = std::move(plan);
  return {};
}
}
