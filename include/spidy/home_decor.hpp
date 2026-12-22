#pragma once
#include "math.hpp"
#include <cstdint>

// Peter moved in (the player, December 22: "the pictures in the penthouse show
// Norman, is it possible to use the pictures of Peter, MJ, Miles and Aunt May,
// maybe even Uncle Ben"; "a Spider-Man mask or suit laying around"; "swap out
// Harry's bed with Peter's bed"). Everything is the game's own: while the
// player visits the penthouse by the phone, whoever asks the archive's table
// for one of Norman's things gets Peter's. No file is changed, and the story's
// own mission there keeps Norman's.
//
// Engine independent (tests/core_tests.cpp).
namespace spidy::home_decor {
constexpr std::uint64_t assetId(const char* path) {
    constexpr std::uint64_t poly = 0xC96C5795D7870F42ull;
    std::uint64_t c = poly;
    for (; *path; ++path) {
        c ^= static_cast<unsigned char>(*path);
        for (int k = 0; k < 8; ++k)
            c = c & 1 ? (c >> 1) ^ poly : c >> 1;
    }
    return (c >> 2) | 0x8000000000000000ull;
}
struct Swap {
    std::uint64_t his, peters;
};
#define SPIDY_SWAP(a, b) {assetId(a), assetId(b)}
inline constexpr Swap swaps[] = {
    // The big portrait over the mantel: May and Ben. Family photo: Peter, MJ and Harry. Emily: his graduation.
    SPIDY_SWAP("textures/rparong/props/osborn_photos/norman_harryportrait_c.texture",
               "textures/rparong/props/meet_peter_auntmay_ben_photo/meet_peter_auntmay_ben_photo_c.texture"),
    SPIDY_SWAP("textures/rparong/props/osborn_photos/norm_apt_osborn_photo_c.texture",
               "textures/rparong/props/meet_peter_mj_harry_photo/meet_peter_mj_harry_photo_c.texture"),
    SPIDY_SWAP("textures/rparong/props/osborn_photos/norm_apt_emily_photo_c.texture",
               "textures/ogonzalez/feas_may_photos/feast_may_peter_grad_photo_c.texture"),
    // The framed awards: MJ, a selfie, Miles.
    SPIDY_SWAP("textures/rparong/props/normans_apt_awards/normanapt_award_01_c.texture",
               "ui/textures/hud/communicator/callers/communicator_mj_portrait.texture"),
    SPIDY_SWAP("textures/rparong/props/normans_apt_awards/normanapt_award_02_c.texture",
               "ui/textures/pause/map/selfie_spiderman.texture"),
    SPIDY_SWAP("textures/rparong/props/normans_apt_awards/normanapt_award_03_c.texture",
               "ui/textures/hud/communicator/callers/communicator_miles_portrait.texture"),
    // Magazine covers and plaques: young Peter, May and Peter, his photographs, his diploma, a drawing.
    SPIDY_SWAP("environment/props/manmade/normans_apartment/rp_osborn_photo_frame_04/rp_osborn_photo_frame_04.model",
               "environment/outsourcing/dhruva/manmade/os_pictureframe_01/os_feast_may_photo_02/os_feast_may_photo_02.model"),
    SPIDY_SWAP("environment/building_kits/feast_homelss_shelter/og_feast_martin_li_parents_pictures_01/og_feast_martin_li_parents_pictures_01.model",
               "environment/outsourcing/dhruva/manmade/os_pictureframe_01/os_feast_may_photo_03/os_feast_may_photo_03.model"),
    SPIDY_SWAP("environment/props/manmade/normans_apartment/rp_osborn_photo_frame_02/rp_osborn_photo_frame_02.model",
               "environment/global/prop/gbl_prop_cine_peter_photos_nyc_01/gbl_prop_cine_peter_photos_nyc_01.model"),
    SPIDY_SWAP("environment/props/manmade/normans_apartment/rp_osborn_photo_frame_01/rp_osborn_photo_frame_01.model",
               "environment/props/manmade/rv_cine_peters_diploma_01/rv_cine_peters_diploma_01.model"),
    SPIDY_SWAP("environment/props/manmade/rv_normans_apt_harry_plaque_01/rv_normans_apt_harry_plaque_01.model",
               "environment/props/manmade/os_backpack_collectible_homemade_comic/os_backpack_collectible_homemade_comic.model"),
    // A painting: the poster of Crusher Hogan against the Spider.
    SPIDY_SWAP("environment/props/manmade/normans_apt_prop_wall_painting_01/normans_apt_prop_wall_painting_01.model",
               "environment/global/prop/gbl_prop_cine_peter_wrestling_poster_01/gbl_prop_cine_peter_wrestling_poster_01.model"),
    // Norman's mask: Spider-Man's. Campaign buttons: comics. A trophy: the plush Spidey. The console: Peter's.
    SPIDY_SWAP("environment/props/manmade/mk_normans_apt_mask/mk_normans_apt_mask.model",
               "characters/cinematic/cine_prop_classicsuit_mask_sim/cine_prop_classicsuit_mask_sim.model"),
    SPIDY_SWAP("environment/props/manmade/normans_apartment/normans_apt_clue_campaign_buttons/normans_apt_clue_campaign_buttons.model",
               "environment/global/prop/gbl_prop_cine_peter_comic_books_01/gbl_prop_cine_peter_comic_books_01.model"),
    SPIDY_SWAP("environment/building_kits/ottos_lab/rv_ottos_lab_trophy_02/rv_ottos_lab_trophy_02.model",
               "environment/global/prop/gbl_prop_cine_spidey_plushie_02/gm_gbl_prop_cine_spidey_plushie_02_low.model"),
    SPIDY_SWAP("environment/outsourcing/dhruva/manmade/os_normans_apt_gaming_console/os_normans_apt_gaming_console.model",
               "environment/global/prop/gbl_prop_cine_peter_game_console_01/gbl_prop_cine_peter_game_console_01.model"),
    // Harry's bed: Peter's.
    SPIDY_SWAP("environment/outsourcing/xpec/manmade/os_bedroomset_04/os_bedroomset_04_bed/os_bedroomset_04_bed.model",
               "environment/global/prop/gbl_prop_peter_cine_apt_set_01/gm_cine_peter_apt_bed_01/gm_cine_peter_apt_bed_01.model"),
};
#undef SPIDY_SWAP
constexpr std::uint64_t instead(std::uint64_t id) {
    for (const auto& s : swaps)
        if (s.his == id)
            return s.peters;
    return id;
}
// Whether his things are up: from the visit asked for until some time after
// he left; a visit that never arrived is forgotten.
struct Lease {
    bool on{}, been{};
    std::uint64_t since{};
    void ask(std::uint64_t now) {
        on = true;
        been = false;
        since = now;
    }
    void see(bool home, std::uint64_t now) {
        if (!on)
            return;
        if (home) {
            been = true;
            since = now;
        } else if (now - since > (been ? 20000u : 120000u))
            on = false;
    }
};
// What lies about, by the closet: actors of the game's, on the floor.
struct Thing {
    const char* actor;
    Vec3 at, forward;
};
inline constexpr Thing things[] = {
    {"characters/cinematic/cine_prop_spiderman_suit/cine_prop_spiderman_suit.actor", {345.2f, 221.76f, -1361.0f}, {.5f, 0, .87f}},
    {"characters/prop/prop_backpack/prop_backpack_marketing.actor", {346.7f, 221.75f, -1359.7f}, {-.7f, 0, .7f}},
    {"environment/global/prop/gbl_prop_peter_cine_apt_set_01/gm_cine_peter_apt_pizza_boxes_01/gm_cine_peter_apt_pizza_boxes_01.actor",
     {344.1f, 221.75f, -1359.5f}, {.3f, 0, .95f}},
};
} // namespace spidy::home_decor
