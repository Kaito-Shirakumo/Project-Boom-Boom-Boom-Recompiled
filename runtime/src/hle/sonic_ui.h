#pragma once
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>
#include "../sonic_options.h"

namespace sonic_ui {
constexpr uint32_t controls_size = 6695;
constexpr uint32_t actions_capacity(uint32_t size) {
    return size == controls_size ? size + 4096 : size;
}

// OptionsControlsView.controlsButtonBarChanged joins all controller choices
// at 0xe7f. Add a child to the same drcContainer as Start, so the existing
// video view, timeline visibility and alpha control the line and text together.
inline uint32_t scanner_label(uint8_t* p, uint32_t size, uint32_t lang) {
    if (size != controls_size || std::memcmp(p+513,"ui/controller_drc_bg",20) ||
        std::memcmp(p+704,"showControlsGamepad",19) ||
        std::memcmp(p+0x988,"\x9d\x02\0\x98\x10",5) ||
        std::memcmp(p+0xcf5,"\x8e\x08\0\0\0\0\x04\x29\0\x7f\x01",11) ||
        p[0xe7f] != 0x4f) return 0;
    constexpr const char* labels[] = {"スキャナー", "Scanner", "Scanner", "Scanner", "Scanner", "Escáner"};
    std::vector<uint8_t> code;
    auto emit = [&](std::initializer_list<uint8_t> bytes) { code.insert(code.end(),bytes); };
    // AVM1 Push operands, using the original class's constant pool.
    auto reg = [&](uint8_t n) { emit({0x96,2,0,4,n}); };
    auto key = [&](uint8_t n) { emit({0x96,2,0,8,n}); };
    auto str = [&](const char* s) {
        auto len = std::strlen(s);
        emit({0x96,uint8_t(len+2),0,0});
        code.insert(code.end(),s,s+len+1);
    };
    auto num = [&](uint32_t n) {
        emit({0x96,5,0,7,uint8_t(n),uint8_t(n>>8),uint8_t(n>>16),uint8_t(n>>24)});
    };
    auto save = [&](uint8_t n) { emit({0x87,1,0,n,0x17}); };
    auto call = [&](const char* method) { str(method); emit({0x52,0x17}); };
    auto skip = [&]() { emit({0x9d,2,0,0,0}); return code.size(); };
    reg(1); key(48); emit({0x4e}); save(2); // this.drcContainer
    reg(2); key(5); emit({0x4e,0x12}); auto hidden = skip();
    reg(2); str("scannerLabel"); emit({0x4e}); auto exists = skip();
    num(90); str("scannerLabel"); num(2);
    reg(2); key(98); emit({0x4e}); call("duplicateMovieClip");
    reg(2); str("scannerLabel"); emit({0x4e}); save(3);
    reg(3); str("_x"); num(1011); emit({0x4f});
    reg(3); str("_y"); num(579); emit({0x4f});

    // Same 80-twip white stroke and right-hand alignment as the Start leader.
    num(100); num(0xffffff); num(4); num(3); reg(3); call("lineStyle");
    num(-123); num(-135); num(2); reg(3); call("moveTo");
    num(7); num(-10); num(2); reg(3); call("lineTo");
    auto resolve = [&](size_t end) {
        auto delta = code.size()-end;
        code[end-2] = uint8_t(delta);
        code[end-1] = uint8_t(delta>>8);
    };
    resolve(exists);
    // Refresh the caption on each tab change, even if the scanner clip exists.
    auto variant = [&](int family, auto body) {
        // ActionPush integer, Equals2, Not, If. The first integer is updated
        // by the player before executing the two controls functions.
        num(0x53420001); num(0x53420000+family); emit({0x49,0x12});
        auto next = skip(); body(); resolve(next);
    };
    for(int f=1;f<=3;++f) variant(f,[&]{
        reg(2);str("scannerLabel");emit({0x4e});key(76);emit({0x4e});key(13);
        str(f==2?"Create  ":f==3?"View  ":"");str(labels[lang<6 ? lang : 1]);emit({0x21,0x4f});
    });
    resolve(hidden);
    auto scanner=std::move(code);
    code.clear();
    // At the common end of showControlsGamepad the game has resolved each
    // localized label. Register 2 still holds the vehicle mode (1 = road).
    auto prefix=[&](uint8_t label,const char* name){
        reg(1);key(label);emit({0x4e,0x12});auto missing=skip();
        reg(1);key(label);emit({0x4e});key(76);emit({0x4e});key(13);str(name);
        reg(1);key(label);emit({0x4e});key(76);emit({0x4e});key(13);
        emit({0x4e,0x21,0x4f});resolve(missing);
    };
    for(int f=1;f<=3;f++) variant(f,[&]{
        if(f!=1){
            prefix(90,f==2?"Triangle  ":"Y  ");prefix(92,f==2?"Circle  ":"B  ");
            prefix(94,f==2?"Cross  ":"A  ");prefix(96,f==2?"Square  ":"X  ");
            prefix(98,f==2?"Options  ":"Menu  ");
            reg(2);num(1);emit({0x49});auto road=skip();
            prefix(81,f==2?"L1  ":"LB  ");prefix(87,f==2?"R1  ":"RB  ");resolve(road);
        }
        reg(2);num(1);emit({0x49,0x12});auto other=skip();
        prefix(81,f==2?"L2  ":f==3?"LT  ":"ZL  ");
        prefix(87,f==2?"R2  ":f==3?"RT  ":"ZR  ");resolve(other);
    });
    if (code.size()+scanner.size()>actions_capacity(size)-size ||
        p[0x1101]!=0x95 || p[0x1102]!=4 || p[0x1598]!=0x4f) return 0;
    std::memmove(p+0x1598+code.size(),p+0x1598,size-0x1598);
    std::memcpy(p+0x1598,code.data(),code.size());
    auto extra=code.size();
    for(auto at:{0x98b,0x1101}){
        unsigned n=p[at]+256*p[at+1]+extra;p[at]=uint8_t(n);p[at+1]=uint8_t(n>>8);
    }
    size+=extra;
    code=std::move(scanner);
    // Preserve all internal branch targets. Only the class guard and
    // DefineFunction2 body length span this insertion.
    std::memmove(p+0xe7f+code.size(),p+0xe7f,size-0xe7f);
    std::memcpy(p+0xe7f,code.data(),code.size());
    for (auto at : {0x98b,0xcfe}) {
        unsigned value = p[at] + (p[at+1]<<8) + code.size();
        p[at] = uint8_t(value);
        p[at+1] = uint8_t(value>>8);
    }
    return uint32_t(code.size()+extra);
}

// Only patch the marked integer operands, never the GFX constant pool.
inline void select_controls(uint8_t* p,unsigned size,unsigned start) {
    if (size<=controls_size || size>actions_capacity(controls_size) ||
        std::memcmp(p+513,"ui/controller_drc_bg",20)) return;
    unsigned shift=p[0xcfe]+256*p[0xcff]-(0xe7f-0xd00);
    if(shift>size-controls_size || (start!=0xd00 && start!=0x1103+shift))return;
    const unsigned begin=start==0xd00?0xe7f:0x1598+shift;
    const unsigned end=start==0xd00?begin+shift:0x1598+size-controls_size;
    int family=sonic::layout();
    for(unsigned i=begin;i+16<=end;i++)
        if(!std::memcmp(p+i,"\x96\x05\0\x07",4) &&
           !std::memcmp(p+i+5,"\0BS\x96\x05\0\x07",7) &&
           !std::memcmp(p+i+13,"\0BS",3)) p[i+4]=uint8_t(family);
}

// The BRB localization table has two big-endian columns: key and UTF-16
// offset. Match the actual language pack, including console fallbacks.
inline int tutorials(uint8_t* data, uint32_t size) {
    using Text = std::u16string_view;
    struct Pack { Text prefix, lines[3]; };
    static constexpr Pack packs[] = {
        {u"Tippe", {
            u"Drücke auf dem Controller die Select-Taste (-), um Schatz-Spuren aufzudecken.",
            u"Drücke auf dem Controller die Select-Taste (-), um einen geheimen Pfad zu Schätzen freizulegen.",
            u"Drücke auf dem Controller die Select-Taste (-), um Geheimnisse aufzudecken."}},
        {u"Tap", {
            u"Press Select (-) on the controller to reveal Shiny trails.",
            u"Press Select (-) on the controller to reveal a secret path to Shinies.",
            u"Press Select (-) on the controller to reveal secrets."}},
        {u"Touche", {
            u"Appuie sur Select (-) de la manette pour voir les traces menant aux zirgouflex.",
            u"Appuie sur Select (-) de la manette pour révéler un chemin secret vers les zirgouflex.",
            u"Appuie sur Select (-) de la manette pour révéler des secrets."}},
        {u"Tocca", {
            u"Premi Select (-) sul controller per mostrare le tracce che portano ai Luccicosi.",
            u"Premi Select (-) sul controller per rivelare il percorso segreto fino ai Luccicosi.",
            u"Premi Select (-) sul controller per scoprire i segreti."}},
        {u"Toca", {
            u"Pulsa Select (-) en el mando para revelar los rastros de los relucitos.",
            u"Pulsa Select (-) en el mando para revelar el camino secreto que lleva a los relucitos.",
            u"Pulsa Select (-) en el mando para descubrir secretos."}},
        {u"隠しアイテム", {
            u"コントローラーのセレクトボタン (-) を押して\nシャイニーの隠し場所を調べよう！",
            u"コントローラーのセレクトボタン (-) を押して\nシャイニーが隠されたルートを表示しよう！",
            u"コントローラーのセレクトボタン (-) を押して\n隠しアイテムを探そう！"}},
    };
    auto word = [&](uint32_t off) {
        uint32_t v;
        std::memcpy(&v, data + off, 4);
        return __builtin_bswap32(v);
    };
    if (!data || size < 16 || word(4) != 2) return 0;
    uint32_t n = word(0);
    if (n > (size-16)/8) return 0;
    uint32_t base = 16 + 8*n, off[3]{};
    constexpr uint32_t ids[] = {0xaf14b172, 0xdf7e45fd, 0x88d5b8b5};
    for (uint32_t i=0; i<n; ++i) {
        uint32_t key = word(16+4*i);
        for (int k=0; k<3; ++k)
            if (key == ids[k]) {
                uint32_t pos = word(16+4*(n+i));
                if (pos >= (size-base)/2) return 0;
                off[k] = base + 2*pos;
            }
    }
    if (!off[0] || !off[1] || !off[2]) return 0;
    auto unit = [&](uint32_t pos) { return (data[pos]<<8) | data[pos+1]; };
    for (const auto& pack : packs) {
        size_t matched = 0;
        while (matched < pack.prefix.size() && matched < (size-off[2])/2 &&
               unit(off[2]+2*matched) == pack.prefix[matched]) ++matched;
        if (matched != pack.prefix.size()) continue;
        for (int k=0; k<3; ++k) {
            if (pack.lines[k].size() >= (size-off[k])/2) return 0;
            for (size_t j=0; j<pack.lines[k].size(); ++j)
                if (!unit(off[k]+2*j)) return 0;
        }
        for (int k=0; k<3; ++k) {
            uint32_t p = off[k];
            for (char16_t ch : pack.lines[k]) {
                data[p++] = ch >> 8;
                data[p++] = ch & 255;
            }
            data[p] = data[p+1] = 0;
        }
        return 3;
    }
    return 0;
}

// LogbookView shares button 5 between TV switching and player 2 dropout.
// Retain the co-op command and use the view's own p2Active expression for visibility.
inline bool logbook(uint8_t* p, uint32_t size) {
    if (!p || size < 0x1692 || size > 0x1800 ||
        std::memcmp(p, "\x88\xae\x08\x9a\0_global", 12) ||
        std::memcmp(p+0x11e5, "FSCommand:playOnTv", 18) ||
        std::memcmp(p+0x1201, "FSCommand:playOffTv", 19) ||
        std::memcmp(p+0x11a5, "\x9d\x02\0\x17\0", 5) ||
        std::memcmp(p+0x15ec, "\x99\x02\0\xa0\0", 5) || p[0x1691] != 0x4f) return false;
    p[0x11a8] = 0x6c; // if (!p2Active) skip both TV commands, to 0x1216
    p[0x15ef] = 0x16; // rejoin after the single-player disable call
    constexpr uint8_t target[] = {0x96,4,0,4,1,8,0x1d,0x4e,0x96,2,0,8,5};
    uint8_t* q = p+0x1607;
    std::memset(q, 0x17, 0x1691-0x1607); // single-byte padding behind the jump
    std::memcpy(q, target, sizeof target);
    q += sizeof target;
    std::memcpy(q, p+0x1583, 0x159e - 0x1583); // OptionsSetGet.__get__p2Active()
    q += 0x159e - 0x1583;
    *q++ = 0x4f; // SetMember
    *q++ = 0x99; *q++ = 2; *q++ = 0;
    *q = uint8_t((p+0x1691)-(q+2));
    q[1] = 0;
    return true;
}
}

