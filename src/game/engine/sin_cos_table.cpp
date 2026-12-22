#include "game/engine/sin_cos_table.h"

#include "crt/game_sine.h"

namespace albw {

const SinCosTable& sinCosTable() {
    static const SinCosTable table = [] {
        SinCosTable t;
        const albw_crt::GameSineRow* const rows = albw_crt::game_sine_rows();
        for (int i = 0; i < 256; ++i) {
            t.row[i][0] = rows[i].sin;
            t.row[i][1] = rows[i].dsin;
            t.row[i][2] = rows[i].cos;
            t.row[i][3] = rows[i].dcos;
        }
        return t;
    }();
    return table;
}

}  // namespace albw
