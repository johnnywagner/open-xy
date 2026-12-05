// Exercise the actual native renderer's activation/reset/cache boundary.
#include <screen_drawing.hpp>
#include <cstdio>
#include <cstdlib>
#define require(value) do { if (!(value)) { std::fprintf(stderr, "line %d\n", __LINE__); std::abort(); } } while (0)

static opxy::u32 token = 1;
opxy::u32 sdk_screen_activation(opxy::u32 page, opxy::u32) { return page == 84 ? token : 0; }
void sdk_display_note_activity(opxy::u32, opxy::draw::Input*) {}
void sdk_note_pitches(opxy::u32, opxy::u8*, opxy::u8*) {}
void sdk_sample_overview_update(opxy::u32) {}
const void* sdk_screen_with_asset(const char*) { return nullptr; }
opxy::i32 sdk_track_word(opxy::u32, opxy::u32) { return 0; }
opxy::u32 sdk_knob_fade(opxy::u32) { return 0; }
struct Machine {
    static const bool sample = false; static const bool stock_artwork = false; static const char* const ids[2];
    static const bool envelope = false; static const opxy::u32 borrow_count = 0;
    static const opxy::screen::Borrow borrow[1];
};
const char* const Machine::ids[2] = {"node", "palette"};
__attribute__((unused)) const opxy::screen::Borrow Machine::borrow[1] = {{0, "", ""}};

int main() {
    using namespace opxy;
    using Renderer = screen::Drawing<Machine>;
    Renderer::Object object = {};
    object.base.page = 84;
    screen::Controls controls = {}; controls.valid = true;
    object.keys[0] = 77;
    Renderer::animate(&object, controls);
    require(binding::resets == 1 && binding::renders == 1 && object.keys[0] == 0);
    require(screen::display_state.ticks == 1);
    // Same page/track must preserve state and the applied geometry key.
    object.keys[0] = 77;
    Renderer::animate(&object, controls);
    require(binding::resets == 1 && object.keys[0] == 77 && screen::display_state.ticks == 2);
    token = 2;
    Renderer::animate(&object, controls);
    require(binding::resets == 2 && object.keys[0] == 0 && screen::display_state.ticks == 1);
    // Invalid controls defer activation until a frame can render.
    object.keys[0] = 77; token = 3; controls.valid = false;
    Renderer::animate(&object, controls);
    require(binding::resets == 2 && binding::renders == 3 && object.keys[0] == 77);
    controls.valid = true;
    Renderer::animate(&object, controls);
    require(binding::resets == 3 && object.keys[0] == 0 && screen::display_state.ticks == 1);
    token = 0; object.keys[0] = 77;
    Renderer::animate(&object, controls);
    require(binding::resets == 3 && object.keys[0] == 77);
    // Elements by name, and by child index through a named group.
    using Retained = screen::RetainedDrawing<binding::Frame>;
    Retained::Object held = {};
    require(Retained::element(&held, "group") == static_cast<void*>(screen::group_child));
    require(Retained::element(&held, "group/3") == static_cast<void*>(&screen::group_child[3]));
    require(!Retained::element(&held, "group/4") && !Retained::element(&held, "group/3/0"));
    require(!Retained::element(&held, "other") && !Retained::element(&held, "other/1"));
    std::puts("native display activation resets state and geometry caches only on a new active token");
}
