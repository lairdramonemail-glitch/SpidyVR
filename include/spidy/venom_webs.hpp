#pragma once
#include <cstdint>

// The game's web materials the player's "Venom Webs V2" (tiffsomniac) has black
// ones for, by their asset ids, and which of its three each one gets.
namespace spidy::venom_webs {
struct Web {
    std::uint64_t id;
    unsigned kind;
};
constexpr const char* paths[] = {"spidy/venom_web.material", "spidy/venom_sheet.material", "spidy/venom_mark.material"};
constexpr Web webs[] = {
    {0x80a81aa1f694ae74ull, 1}, {0x8188089673719b7full, 0}, {0x8216420c71fdb7b7ull, 1}, {0x822fd344c3423c37ull, 0},
    {0x8238fb6adda4ee58ull, 1}, {0x82bfee8627562901ull, 1}, {0x87ed92f64d00ad06ull, 1}, {0x8b3bbebe7c620d66ull, 1},
    {0x8b96a70780407f1bull, 0}, {0x8bcc09f4408730a8ull, 1}, {0x8c66fd8fbb4aaf29ull, 1}, {0x8d198308cda1aafeull, 1},
    {0x8d3bb70cd4f4f85bull, 1}, {0x8e2fef6ff0a28920ull, 1}, {0x8e5637207c72bd07ull, 0}, {0x8e861838a966b11full, 1},
    {0x8eb43636df609c73ull, 1}, {0x8ef26df235e8650aull, 1}, {0x8f83ed717ecef0e7ull, 1}, {0x8fd6956ab9f57ae3ull, 2},
    {0x9046b43b9b731069ull, 1}, {0x9196a536c1822f72ull, 1}, {0x9225d1421490b420ull, 1}, {0x923e3bf16d110bb4ull, 1},
    {0x9348ed6a3c85a677ull, 0}, {0x937cf94035692cf0ull, 0}, {0x9387d19a29d7cee8ull, 0}, {0x93953609dd07f4cdull, 1},
    {0x93d3bc48d2f0c214ull, 1}, {0x941b3af31bf13152ull, 0}, {0x95abbda2d0efee8dull, 0}, {0x965b233dbe8b6223ull, 1},
    {0x96a95193c955c9b6ull, 0}, {0x96b31ea067151fe4ull, 0}, {0x976f5f5ef2351ffbull, 1}, {0x988b916a0233553dull, 1},
    {0x98e6949601aa23d7ull, 1}, {0x9978ab6d056c08a7ull, 1}, {0x9a6a49803f74b9dfull, 1}, {0x9ad66ec20ec83830ull, 1},
    {0x9cdef6ace017f420ull, 1}, {0x9e14344e800f0ef2ull, 1}, {0x9fc8208a7f5032daull, 1}, {0x9fca7e90a19a7ce7ull, 1},
    {0xa02127ebbf4e6797ull, 1}, {0xa057c652e5cf39e5ull, 0}, {0xa117a442fa30d39bull, 1}, {0xa23dc4167a97495full, 0},
    {0xa28268128ae52223ull, 1}, {0xa2a09f9ed5437b29ull, 1}, {0xa581b19010507e2bull, 1}, {0xa59ec7d3bfc64d6aull, 1},
    {0xa60258fc6148366dull, 0}, {0xa6387ad653c7347aull, 0}, {0xa7cc070c7b6e9bf2ull, 2}, {0xaac7682ba8b6a315ull, 1},
    {0xaaf17182e4a95c83ull, 1}, {0xaaf9644e1b653bafull, 1}, {0xab479c328c3b9f47ull, 1}, {0xab4c2e2a3b141b1aull, 1},
    {0xab5103c7ace84935ull, 1}, {0xabb330423b82f2e4ull, 2}, {0xabbcc0c0136c8d7full, 0}, {0xaead913321b885d4ull, 1},
    {0xaf16a83489637264ull, 0}, {0xafda3bf8d174b6aaull, 1}, {0xb08360a85fdbde01ull, 1}, {0xb14ebe900da5f2adull, 0},
    {0xb2065c791cf5274cull, 1}, {0xb279ec3eb7b288b9ull, 1}, {0xb281d47ac84b6cc0ull, 1}, {0xb4919d0d1e70717full, 1},
    {0xb49895d4e2f44684ull, 2}, {0xb54f92a85db499f5ull, 0}, {0xb77fea1ae77220a8ull, 2}, {0xb7abcdd853d1a713ull, 1},
    {0xb820870fae0c650eull, 1}, {0xb8afa0da5c3c760dull, 1}, {0xb8f82edc741e9d8eull, 1}, {0xba6a6c836b956cd4ull, 1},
    {0xba86d9187662e3edull, 1}, {0xbaf7472715f8f54bull, 1}, {0xbb1a937818158223ull, 1}, {0xbb23dbaedf55afa7ull, 1},
    {0xbc2cc455be6be6bfull, 0}, {0xbc81088fdd358760ull, 1}, {0xbd136331296120cdull, 1}, {0xbd41e2805d21bf8eull, 1},
    {0xbde3c345ccdde8bcull, 1}, {0xbf0ac4bba14994faull, 0}, {0xbf64d87e6d9cbce9ull, 1},
};
} // namespace spidy::venom_webs
