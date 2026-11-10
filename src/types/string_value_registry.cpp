#include "public/types/string_value_registry.hpp"
#include <cassert>
#include <string>
#include <unordered_map>

struct string_registry {
  using mapping = std::unordered_map<std::string, uint32_t>;
  using mapped_type = mapping::mapped_type;
  mapping label_map;
  labeller_fn *get_label;
  labeller_context_fn *get_label_context;
  void *context;
  const mapped_type default_label{};
};

string_registry *string_registry_make(labeller_fn *labeller) {
  assert(labeller != nullptr);
  string_registry *registry = new string_registry{};
  registry->get_label = labeller;
  registry->get_label_context = nullptr;
  registry->context = nullptr;
  return registry;
}

string_registry *string_registry_make_with_context(labeller_context_fn *labeller,
                                                  void *context) {
  assert(labeller != nullptr);
  string_registry *registry = new string_registry{};
  registry->get_label = nullptr;
  registry->get_label_context = labeller;
  registry->context = context;
  return registry;
}

void string_registry_apply(string_registry *registry,
                           string_registry_callback *callback, void *data) {
  assert(callback != NULL);
  for (auto &[key, value] : registry->label_map) {
    callback(key.c_str(), value, data);
  }
}

void string_registry_delete(string_registry *registry) {
  assert(registry != NULL);
  delete registry;
}

uint32_t string_registry_insert(string_registry *registry, const char *str) {
  assert(registry != NULL);
  auto label = registry->label_map[str];
  if (label == registry->default_label) {
    if (registry->get_label_context != nullptr) {
      label = registry->get_label_context(registry->context);
    } else {
      label = registry->get_label();
    }
    registry->label_map[str] = label;
  }
  return label;
}
