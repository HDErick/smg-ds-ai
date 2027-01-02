// DS replacement: the sky is a hardware layer behind the 3D scene.
static void draw_sky(uint8_t* framebuffer, const uint8_t* sky, fx yaw, fx pitch){
    static const char sun[] = "galaxyreactor_sun";                  // as in tools/skies.py
    const Camera* c = &g_game.camera;
    bool here = sky == g_game.stage.sky && yaw == c->orientation.x && pitch == c->orientation.y;       // not the map's
    if(!here || !screen_sky_round(bowser_in_sun() ? sun : gx_stage_name(g_game.stage_index), &c->front.x, &c->up.x, VIEW_CLIP_X)) screen_sky(sky, yaw, pitch);
}
