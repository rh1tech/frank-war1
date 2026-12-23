        /* frank-war1: the engine's functions that run from SRAM (CMakeLists.txt,
         * .ram_hot): those the profiler (~C prof~) finds most often */
        *war_engine.dir*(.text.render_texture* .text.tile_cached* .text.FSDL_Render* .text.FSDL_UpdateTexture)
        *war_engine.dir*(.text.updateFoW .text.determineFoWTypes .text.renderMinimap .text.renderForest .text.renderUnit)
        *war_engine.dir*(.text.wai_updateAIPlayers .text.wai_gatherTargetsNow .text.wai_countPlayers)
        *war_engine.dir*(.text.wst_getActive* .text.wst_is* .text.wst_deref .text.wst_findStateInStack .text.wst_has* .text.wst_peekAt)
        *war_engine.dir*(.text.wst_getTypeArray .text.wst_processPending*)
        *war_engine.dir*(.text.wact_updateAction .text.wanim_updateAnimations .text.wmv_buildGrids .text.wgrid_build)
        *war_engine.dir*(.text.we_findEntity* .text.we_renderEntitiesOfType .text.we_renderEntity* .text.wu_getUnitCenter* .text.wu_getUnitSize)
        *war_engine.dir*(.text.wos_tick .text.wos_tickStatuses .text.wos_syncTile .text.wos_deathTick .text.wos_refreshVisibility)
        *war_engine.dir*(.text.wmap_isAny* .text.wr_subImage)
