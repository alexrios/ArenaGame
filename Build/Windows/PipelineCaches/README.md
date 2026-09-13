# Arena DX12 SM6 stable cache

Generated with Unreal 5.8.2 on 2026-09-13 by Tools/collect_arena_pso.py and the native ShaderPipelineCacheTools commandlet. The initial coverage ran 20 scenarios: three presets, eight maps, native and legacy character rosters, and the eight real training weapon abilities.

ArenaCoverage_ArenaGame_PCD3D_SM6.spc expands to 234 runtime PSOs (227 graphics, 7 compute), with zero rejected entries in the verified cook. It contains stable shader descriptions, not a GPU-driver cache. It does not cover D3D11, Vulkan, ray tracing or every possible gameplay/material permutation.

After importing or changing shaders/content, cook a Development package with matching stable shader keys, close Editor/PIE, then run:

    python Tools/collect_arena_pso.py <packaged-executable> --output <new-directory> --expand
    python Tools/package_arena.py --output <new-final-package> --skip-build

Inspect coverage.json, screenshots and expand.log. Verify that the new cook includes graphics PSOs and that the packaged runtime opens and compiles the cache. --skip-build is valid only if the game binary is current. The collector snapshots the keys currently in Saved/Cooked; always supply the executable from that same cook.

The game retains automatic component precaching. Extend coverage after significant changes instead of assuming this bundle guarantees hitch-free gameplay. See [performance policy and validation](../../../docs/PERFORMANCE.md) for measurements and limitations.
