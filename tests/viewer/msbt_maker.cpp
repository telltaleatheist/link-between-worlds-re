// A made-up message file, from the message tests' own builder (tests/assets/message_tests.cpp), included with its main renamed.
#define main message_tests_main
#include "../assets/message_tests.cpp"
#undef main

#include "maker.h"

Blob make_msbt() {
    std::vector<M> msgs;
    msgs.push_back({"T_Title_00", text(u"Hello"), {}});
    msgs.push_back({"L_Btn_00_T_Name_00", text(u"Part text"), {}});
    msgs.push_back({"T_Name_00", text(u"Plain name"), {}});
    std::vector<uint16_t> val = text(u"User ");
    cat(val, tag(1, 3, {}));
    msgs.push_back({"T_Value_00", val, {}});
    std::vector<uint16_t> col = text(u"A");
    cat(col, tag(0, 3, {9, 0}));
    cat(col, text(u"B"));
    cat(col, tag(0, 3, {0xFF, 0xFF}));
    msgs.push_back({"T_Color_00", col, {}});
    return build(msgs);
}

Blob make_msbp() {
    Blob b(0x20, 0);
    const char magic[] = "MsgPrjBn";
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)magic[i];
    b[8] = 0xFF; b[9] = 0xFE;
    b[0x0E] = 1;
    Blob body = {3, 0, 0, 0, 1, 2, 3, 255, 11, 22, 33, 44, 9, 8, 7, 6};
    Blob sec(16, 0);
    sec[0] = 'C'; sec[1] = 'L'; sec[2] = 'R'; sec[3] = '1';
    sec[4] = (uint8_t)body.size();
    sec.insert(sec.end(), body.begin(), body.end());
    b.insert(b.end(), sec.begin(), sec.end());
    return b;
}
