// FutoXBoard non-commercial Linux port. See original LICENSE.md.
#include "engine.h"
#include <cstring>
#include <memory>
#include <utility>
#include <vector>
#include "dictionary/structure/dictionary_structure_with_buffer_policy_factory.h"
#include "dictionary/property/unigram_property.h"
#include "suggest/core/dictionary/dictionary.h"

using namespace latinime;
struct fxb_engine { std::unique_ptr<Dictionary> dict; };

static bool decode(const char *s, size_t n, std::vector<int>& out) {
    if (!s || !n || n > 4u * MAX_WORD_LENGTH) return false;
    for (size_t i = 0; i < n;) {
        unsigned c = static_cast<unsigned char>(s[i++]);
        unsigned more = 0, min = 0;
        if (c < 0x80) {}
        else if (c >= 0xc2 && c <= 0xdf) { c &= 0x1f; more=1; min=0x80; }
        else if (c >= 0xe0 && c <= 0xef) { c &= 0x0f; more=2; min=0x800; }
        else if (c >= 0xf0 && c <= 0xf4) { c &= 7; more=3; min=0x10000; }
        else return false;
        if (more > n-i) return false;
        for (unsigned j=0; j<more; ++j) {
            unsigned b=static_cast<unsigned char>(s[i++]);
            if ((b & 0xc0) != 0x80) return false;
            c=(c<<6)|(b&0x3f);
        }
        if (!c || c<min || c>0x10ffff || (c>=0xd800 && c<=0xdfff)
            || out.size()>=MAX_WORD_LENGTH) return false;
        out.push_back(static_cast<int>(c));
    }
    return true;
}
extern "C" unsigned fxb_abi_version(void) { return 1; }
extern "C" fxb_engine *fxb_create(const char *locale) {
    if (!locale || (std::strcmp(locale,"en") && std::strcmp(locale,"ru")
                    && std::strcmp(locale,"uk"))) return nullptr;
    try {
        const DictionaryHeaderStructurePolicy::AttributeMap attrs{};
        auto policy=DictionaryStructureWithBufferPolicyFactory::newPolicyForOnMemoryDict(
            FormatUtils::VERSION_403, {locale[0],locale[1]}, &attrs);
        if (!policy) return nullptr;
        auto e=std::make_unique<fxb_engine>();
        e->dict=std::make_unique<Dictionary>(nullptr,std::move(policy));
        return e.release();
    } catch (...) { return nullptr; }
}
extern "C" void fxb_destroy(fxb_engine *e) { delete e; }
extern "C" int fxb_add(fxb_engine *e,const char *s,size_t n,int p) {
    if (!e || p<0 || p>255) return FXB_INVALID;
    try {
        std::vector<int> word;
        if (!decode(s,n,word)) return FXB_INVALID;
        const UnigramProperty entry(false,false,false,false,p,HistoricalInfo());
        return e->dict->addUnigramEntry(CodePointArrayView(word),&entry)?FXB_OK:FXB_FAILURE;
    } catch (...) { return FXB_FAILURE; }
}
extern "C" int fxb_lookup(fxb_engine *e,const char *s,size_t n,int *p) {
    if (!e || !p) return FXB_INVALID;
    try {
        std::vector<int> word;
        if (!decode(s,n,word)) return FXB_INVALID;
        int value=e->dict->getProbability(CodePointArrayView(word));
        if (value==NOT_A_PROBABILITY) return FXB_NOT_FOUND;
        *p=value;
        return FXB_OK;
    } catch (...) { return FXB_FAILURE; }
}
extern "C" int fxb_remove(fxb_engine *e,const char *s,size_t n) {
    if (!e) return FXB_INVALID;
    try {
        std::vector<int> word;
        if (!decode(s,n,word)) return FXB_INVALID;
        const CodePointArrayView view(word);
        if (e->dict->getProbability(view)==NOT_A_PROBABILITY) return FXB_NOT_FOUND;
        return e->dict->removeUnigramEntry(view)?FXB_OK:FXB_FAILURE;
    } catch (...) { return FXB_FAILURE; }
}
