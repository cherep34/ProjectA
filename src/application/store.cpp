#include "store.h"

void Store::mset(std::vector<std::pair<std::string, std::unique_ptr<IValue>>> pairs) {
    for (const auto& [key, value] : pairs) {
        emit_event(key, "KeyChanged", "MSET");
    }
    engine->mset(std::move(pairs));
}