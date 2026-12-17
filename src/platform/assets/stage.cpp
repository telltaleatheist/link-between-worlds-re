#include "stage.h"

#include <cmath>

namespace albw_assets {

namespace {

bool fail(std::string* e, const std::string& why) { if (e) *e = why; return false; }

bool get_int(const ByamlNode& h, const char* key, int32_t* out, bool optional, std::string* e) {
    const ByamlNode* n = h.find(key);
    if (!n) { if (optional) return true; return fail(e, std::string("an actor has no ") + key); }
    if (!n->is_number()) return fail(e, std::string(key) + " is not a number");
    *out = (int32_t)n->as_int();
    return true;
}

bool read_actor(const ByamlNode& h, bool system, StageActor* a, std::string* e) {
    if (h.kind != ByamlKind::Hash) return fail(e, "an actor entry is not a hash");
    a->system = system;
    if (!get_int(h, "ID", &a->id, false, e) || !get_int(h, "TYP", &a->type, false, e) || !get_int(h, "UNQ", &a->unique, false, e) ||
        !get_int(h, "SER", &a->serial, true, e) || !get_int(h, "CLP", &a->clip, true, e)) return false;
    if (const ByamlNode* nm = h.find("NME")) {
        if (nm->kind != ByamlKind::String) return fail(e, "NME is not a string");
        a->name = nm->s;
    }
    const ByamlNode* srt = h.find("SRT");
    if (!srt || srt->kind != ByamlKind::Array || srt->items.size() != 9) return fail(e, "SRT is not nine numbers");
    float v[9];
    for (int k = 0; k < 9; k++) {
        if (!srt->items[k].is_number()) return fail(e, "SRT holds a non-number");
        v[k] = (float)srt->items[k].as_double();
    }
    for (int k = 0; k < 3; k++) { a->scale[k] = v[k]; a->rotation[k] = v[3 + k]; a->position[k] = v[6 + k]; }
    const ByamlNode* arg = h.find("ARG");
    if (!arg || arg->kind != ByamlKind::Array) return fail(e, "ARG is not an array");
    for (const ByamlNode& x : arg->items) {
        if (!x.is_number()) return fail(e, "ARG holds a non-number");
        a->args.push_back(x.as_double());
    }
    if (const ByamlNode* f = h.find("FLG")) {
        if (f->kind != ByamlKind::Array || f->items.size() != 4) return fail(e, "FLG is not four numbers");
        for (int k = 0; k < 4; k++) {
            if (!f->items[k].is_number()) return fail(e, "FLG holds a non-number");
            a->flags[k] = (int32_t)f->items[k].as_int();
        }
    }
    if (const ByamlNode* l = h.find("LNK")) a->link_count = l->kind == ByamlKind::Array ? l->items.size() : 0;
    return true;
}

}  // namespace

bool stage_from_byaml(const ByamlNode& root, Stage* out, std::string* error) {
    *out = Stage();
    if (root.kind != ByamlKind::Hash) return fail(error, "the stage file's root is not a hash");
    const ByamlNode* objs = root.find("Objs");
    const ByamlNode* sys = root.find("System");
    if (!objs || objs->kind != ByamlKind::Array) return fail(error, "no Objs list");
    if (!sys || sys->kind != ByamlKind::Array) return fail(error, "no System list");
    for (int pass = 0; pass < 2; pass++) {
        const ByamlNode& list = pass == 0 ? *objs : *sys;
        for (const ByamlNode& h : list.items) {
            StageActor a;
            if (!read_actor(h, pass == 1, &a, error)) { *out = Stage(); return false; }
            out->actors.push_back(std::move(a));
        }
        if (pass == 0) out->object_count = out->actors.size();
    }
    if (const ByamlNode* r = root.find("Rails")) out->rail_count = r->kind == ByamlKind::Array ? r->items.size() : 0;
    return true;
}

bool course_maiamai_from_byaml(const ByamlNode& root, std::vector<CourseMaiamai>* out, std::string* error) {
    out->clear();
    if (root.kind != ByamlKind::Hash) return fail(error, "the course file's root is not a hash");
    const ByamlNode* k = root.find("KST");
    if (!k) return true;       // a course without Maiamai (the dungeons' files have none)
    if (k->kind != ByamlKind::Array) return fail(error, "KST is not an array");
    for (const ByamlNode& e : k->items) {
        if (e.kind != ByamlKind::Array || e.items.size() != 2 || !e.items[0].is_number() || !e.items[1].is_number()) {
            out->clear();
            return fail(error, "a KST entry is not two numbers");
        }
        CourseMaiamai m;
        m.number = (int32_t)e.items[0].as_int();
        m.group = (int32_t)e.items[1].as_int();
        out->push_back(m);
    }
    return true;
}

bool course_stages_from_byaml(const ByamlNode& root, std::vector<CourseStage>* out, std::string* error) {
    out->clear();
    if (root.kind != ByamlKind::Hash) return fail(error, "the course file's root is not a hash");
    const ByamlNode* set = root.find("SET");
    if (!set) return true;
    if (set->kind != ByamlKind::Array) return fail(error, "SET is not an array");
    for (const ByamlNode& e : set->items) {
        const ByamlNode* nme = e.kind == ByamlKind::Hash ? e.find("NME") : nullptr;
        const ByamlNode* pos = e.kind == ByamlKind::Hash ? e.find("POS") : nullptr;
        if (!nme || nme->kind != ByamlKind::String || !pos || pos->kind != ByamlKind::Array || pos->items.size() != 3 || !pos->items[0].is_number() ||
            !pos->items[1].is_number() || !pos->items[2].is_number()) {
            out->clear();
            return fail(error, "a SET entry has no name or no three-number origin");
        }
        CourseStage c;
        c.name = nme->s;
        for (int k = 0; k < 3; k++) c.origin[k] = (float)pos->items[(size_t)k].as_double();
        out->push_back(c);
    }
    return true;
}

std::vector<MaiamaiPlace> maiamai_in_stage(const Stage& s) {
    std::vector<MaiamaiPlace> r;
    for (const StageActor& a : s.actors) {
        if (a.id != kMaiamaiActorId) continue;
        MaiamaiPlace p;
        p.number = a.args.size() > 0 ? (int32_t)a.args[0] : 0;
        p.hiding = a.args.size() > 1 ? (int32_t)a.args[1] : 0;
        for (int k = 0; k < 3; k++) p.position[k] = a.position[k];
        p.appear_flag = a.flags[2];
        r.push_back(p);
    }
    return r;
}

}  // namespace albw_assets
