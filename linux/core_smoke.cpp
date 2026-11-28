// FutoXBoard non-commercial Linux port. See the original LICENSE.md.
// Synthetic dictionary data only; no user text or models.
#include <iostream>
#include <utility>
#include <vector>
#include "dictionary/structure/dictionary_structure_with_buffer_policy_factory.h"
#include "dictionary/property/unigram_property.h"
#include "suggest/core/dictionary/dictionary.h"
#include "utils/char_utils.h"

using namespace latinime;

int main() {
    // This host path relies on LogUtils' non-Android branch, which never
    // dereferences JNIEnv. No JNI_CreateJavaVM or JVM runtime is needed.
    if (CharUtils::toLowerCase('A') != 'a' ||
        CharUtils::toLowerCase(0x0416) != 0x0436 ||
        CharUtils::toLowerCase(0x0407) != 0x0457) {
        std::cerr << "Unicode lowercase regression\n";
        return 1;
    }
    const DictionaryHeaderStructurePolicy::AttributeMap attrs{};
    auto policy = DictionaryStructureWithBufferPolicyFactory::newPolicyForOnMemoryDict(
        FormatUtils::VERSION_403, {'u', 'k'}, &attrs);
    if (!policy) {
        std::cerr << "Cannot create native dictionary\n";
        return 2;
    }
    Dictionary dict(nullptr, std::move(policy));
    const UnigramProperty entry(false, false, false, false, 100, HistoricalInfo());
    const std::vector<std::vector<int>> words{
        {'h','e','l','l','o'},
        {0x043F,0x0440,0x0438,0x0432,0x0435,0x0442},
        {0x043F,0x0440,0x0438,0x0432,0x0456,0x0442}
    };
    for (const auto &word : words) {
        const CodePointArrayView view(word);
        if (!dict.addUnigramEntry(view, &entry) ||
            dict.getProbability(view) == NOT_A_PROBABILITY) {
            std::cerr << "Dictionary insertion/lookup failed\n";
            return 3;
        }
    }
    const std::vector<int> missing{'z','z','z'};
    if (dict.getProbability(CodePointArrayView(missing)) != NOT_A_PROBABILITY) {
        std::cerr << "Absent-word lookup failed\n";
        return 4;
    }
    if (!dict.removeUnigramEntry(CodePointArrayView(words[0])) ||
        dict.getProbability(CodePointArrayView(words[0])) != NOT_A_PROBABILITY) {
        std::cerr << "Dictionary deletion failed\n";
        return 5;
    }
    std::cout << "Native Unicode and dictionary smoke PASS\n";
    return 0;
}
