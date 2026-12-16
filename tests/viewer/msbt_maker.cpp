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
