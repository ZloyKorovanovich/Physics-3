#include "game_structs.h"

#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#include <cimgui.h>

#include <math.h>
#include <stdio.h>

/* The backends are compiled with C linkage. */
bool ImGui_ImplSDL3_InitForSDLRenderer(SDL_Window* window, SDL_Renderer* renderer);
bool ImGui_ImplSDL3_ProcessEvent(const SDL_Event* event);
void ImGui_ImplSDL3_NewFrame(void);
void ImGui_ImplSDL3_Shutdown(void);
bool ImGui_ImplSDLRenderer3_Init(SDL_Renderer* renderer);
void ImGui_ImplSDLRenderer3_NewFrame(void);
void ImGui_ImplSDLRenderer3_RenderDrawData(ImDrawData* data, SDL_Renderer* renderer);
void ImGui_ImplSDLRenderer3_Shutdown(void);

#define INK_BLACK 0
#define INK_GRAY  100
#define INK_WHITE 255
#define GRAY8(value) (0xff000000u | ((ImU32)(value) * 0x010101u))

typedef struct {
    ImDrawList* draw;
    f32         scale;
    ImVec2      origin;
} Canvas;

static const ImU32 black = GRAY8(INK_BLACK);
static const ImU32 gray  = GRAY8(INK_GRAY);
static const ImU32 white = GRAY8(INK_WHITE);

static ImVec2 point(const Canvas* c, f32 x, f32 y) {
    return (ImVec2){c->origin.x + x * c->scale, c->origin.y + y * c->scale};
}

static void line(const Canvas* c, f32 x0, f32 y0, f32 x1, f32 y1, ImU32 color) {
    if(x0 == x1 || y0 == y1) {
        ImVec2 min = point(c, fminf(x0, x1), fminf(y0, y1));
        ImVec2 max = point(c, fmaxf(x0, x1), fmaxf(y0, y1));
        max.x = fmaxf(min.x + 1.0f, max.x);
        max.y = fmaxf(min.y + 1.0f, max.y);
        ImDrawList_AddRectFilled(c->draw, min, max, color, 0.0f, 0);
    } else {
        ImDrawList_AddLine(c->draw, point(c, x0, y0), point(c, x1, y1), color, 1.0f);
    }
}

static void fill(const Canvas* c, f32 x, f32 y, f32 w, f32 h, ImU32 color) {
    ImDrawList_AddRectFilled(c->draw, point(c, x, y), point(c, x + w, y + h), color, 0.0f, 0);
}

static void outline(const Canvas* c, f32 x, f32 y, f32 w, f32 h, ImU32 color) {
    line(c, x, y, x + w, y, color);
    line(c, x, y + h, x + w, y + h, color);
    line(c, x, y, x, y + h, color);
    line(c, x + w, y, x + w, y + h, color);
}

static void hatch(const Canvas* c, f32 x, f32 y, f32 w, f32 h) {
    fill(c, x, y, w, h, gray);
    ImDrawList_PushClipRect(c->draw, point(c, x, y), point(c, x + w, y + h), true);
    for(f32 d = -h + 7.0f; d < w; d += 7.0f) {
        f32 lo = x + d;
        f32 hi = lo + h;
        ImDrawList_AddQuadFilled(c->draw, point(c, lo, y + h), point(c, hi, y),
                                 point(c, hi + 2.0f, y), point(c, lo + 2.0f, y + h), black);
    }
    ImDrawList_PopClipRect(c->draw);
}

static void label(const Canvas* c, f32 x, f32 y, ImU32 color, const char* text) {
    ImDrawList_AddText_Vec2(c->draw, point(c, x, y), color, text, NULL);
}

static void arrow(const Canvas* c, f32 x0, f32 x1, f32 y, ImU32 color) {
    f32 back = x1 > x0 ? -8.0f : 8.0f;
    line(c, x0, y, x1, y, color);
    ImDrawList_AddTriangleFilled(c->draw, point(c, x1, y), point(c, x1 + back, y - 4.0f),
                                 point(c, x1 + back, y + 4.0f), color);
}

/* === projectile comparison === */

static f32 shot_x(f64 x) {
    return 769.0f + (f32)(x - WALL_X) * 9.0f;
}

static void draw_shot(const Canvas* c, const Game* game) {
    label(c, 40, 142, white, "Wall test / 2000 px/s / 10 px wall / 12 px shot");
    label(c, 40, 163, white, game->ticks > 0 ?
          "t = 16.67 ms    Outline = initial position    Arrow = vx" :
          "t = 0 ms    Same initial position and velocity in all three modes");

    for(i32 i = 0; i < MODE_COUNT; i++) {
        const World* world = &game->shots[i];
        f32 y = 247.0f + (f32)i * 167.0f;
        const Body* shot = &world->fast[0];
        char buffer[96];
        label(c, 40, y - 46, white, physics_mode_name((Physics_Mode)i));
        if(game->ticks > 0) {
            if(world->stats.hits) {
                snprintf(buffer, sizeof(buffer), "Reflected at %.2f ms", world->stats.first_hit * 1000.0);
            } else {
                snprintf(buffer, sizeof(buffer), "Tunneled through wall");
            }
            label(c, 40, y - 24, white, buffer);
        }
        snprintf(buffer, sizeof(buffer), "x = %.2f px    vx = %+.0f px/s", shot->p.x, shot->v.x);
        label(c, 40, y + 2, white, buffer);

        for(i32 x = 390; x <= 470; x += 5) {
            f32 grid_x = shot_x(x);
            line(c, grid_x, y - 34, grid_x, y - 27, gray);
            line(c, grid_x, y + 41, grid_x, y + 48, gray);
        }
        line(c, shot_x(390), y, shot_x(470), y, gray);
        hatch(c, shot_x(WALL_X), y - 42, (f32)WALL_WIDTH * 9.0f, 84);

        f32 half = (f32)SHOT_WIDTH * 4.5f;
        f32 p = shot_x(shot->p.x);
        if(game->ticks > 0) {
            outline(c, shot_x(SHOT_X) - half, y - 15, half * 2, 30, gray);
        }
        fill(c, p - half, y - 9, half * 2, 18, white);
        arrow(c, p, p + (shot->v.x > 0.0 ? 56.0f : -56.0f), y + 27, white);
        if(i == MODE_CCD && game->ticks > 0) {
            f32 impact = shot_x(WALL_X - SHOT_WIDTH / 2.0);
            line(c, impact, y - 33, impact, y - 18, white);
            label(c, impact - 21, y - 51, white, "impact");
        }
        if(i == MODE_MULTI) {
            for(i32 x = 390; x <= 470; x += 10) {
                snprintf(buffer, sizeof(buffer), "%d", x);
                label(c, shot_x(x) - 9, y + 53, white, buffer);
            }
            label(c, shot_x(470) - 12, y + 78, white, "x / px");
        }
    }
}

/* === arena === */

static void draw_body(const Canvas* c, const Body* body, b32 projectile) {
    f32 x = 100.0f + (f32)(body->p.x - body->half.x);
    f32 y = 213.0f + (f32)(body->p.y - body->half.y);
    f32 w = (f32)body->half.x * 2.0f;
    f32 h = (f32)body->half.y * 2.0f;
    if(body->inv_mass == 0.0) {
        hatch(c, x, y, w, h);
    } else if(projectile) {
        fill(c, x, y, w, h, white);
    } else {
        fill(c, x, y, w, h, black);
        outline(c, x, y, w, h, white);
    }
}

static void draw_arena(const Canvas* c, const Game* game) {
    const World* world = &game->arena;
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "%s    t = %.2f s    %s", physics_mode_name(game->mode),
             world->time, game->paused ? "paused" : "running");
    label(c, 40, 142, white, buffer);
    snprintf(buffer, sizeof(buffer), "Impacts %llu    240 Hz steps this frame %d",
             (unsigned long long)world->stats.hits, game->fast_steps);
    label(c, 40, 163, white, buffer);

    for(i32 x = 0; x <= WORLD_WIDTH; x += 100) {
        f32 gx = 100.0f + (f32)x;
        snprintf(buffer, sizeof(buffer), "%d", x);
        label(c, gx - 7, 632, white, buffer);
        for(i32 y = 0; y <= WORLD_HEIGHT; y += 100) {
            f32 gy = 213.0f + (f32)y;
            line(c, gx - 3, gy, gx + 4, gy, gray);
            line(c, gx, gy - 3, gx, gy + 4, gray);
        }
    }
    for(i32 y = 0; y <= WORLD_HEIGHT; y += 100) {
        snprintf(buffer, sizeof(buffer), "%d", y);
        label(c, 68, 208.0f + (f32)y, white, buffer);
    }
    label(c, 1086, 655, white, "x / px");
    label(c, 65, 189, white, "y / px");
    ImDrawList_PushClipRect(c->draw, point(c, 100, 213), point(c, 1100, 624), true);
    for(i32 i = 0; i < world->static_count; i++) {
        draw_body(c, &world->statics[i], FALSE);
    }
    for(i32 i = 0; i < world->slow_count; i++) {
        draw_body(c, &world->slow[i], FALSE);
    }
    for(i32 i = 0; i < world->fast_count; i++) {
        const Body* body = &world->fast[i];
        f32 x = 100.0f + (f32)body->p.x;
        f32 y = 213.0f + (f32)body->p.y;
        line(c, x, y, x - (f32)(body->v.x * 0.024), y - (f32)(body->v.y * 0.024), gray);
        draw_body(c, body, TRUE);
    }
    ImDrawList_PopClipRect(c->draw);
    outline(c, 99, 212, WORLD_WIDTH + 2, WORLD_HEIGHT + 2, gray);
    hatch(c, 100, 683, 12, 12);
    label(c, 120, 682, white, "5 obstacles");
    outline(c, 222, 683, 12, 12, white);
    label(c, 242, 682, white, "16 ordinary bodies");
    fill(c, 395, 683, 12, 12, white);
    label(c, 415, 682, white, "3 projectiles");
}

/* === Dear ImGui === */

static void graphics_style(void) {
    const f32 mid = INK_GRAY / 255.0f;
    const ImVec4 dark   = {0, 0, 0, 1};
    const ImVec4 middle = {mid, mid, mid, 1};
    const ImVec4 light  = {1, 1, 1, 1};
    ImGuiStyle* style = igGetStyle();
    for(i32 i = 0; i < ImGuiCol_COUNT; i++) {
        style->Colors[i] = dark;
    }
    style->Colors[ImGuiCol_Text]          = light;
    style->Colors[ImGuiCol_TextDisabled]  = middle;
    style->Colors[ImGuiCol_Border]        = middle;
    style->Colors[ImGuiCol_TitleBgActive] = middle;
    style->Colors[ImGuiCol_ButtonHovered] = middle;
    style->Colors[ImGuiCol_ButtonActive]  = middle;
    style->Colors[ImGuiCol_NavCursor]     = light;
    style->FrameBorderSize = 1.0f;
    style->DisabledAlpha = 1.0f;
    style->AntiAliasedFill = false;
    style->AntiAliasedLines = false;
}

static void control(const char* label_text, Game* game, SDL_Keycode key) {
    if(igButton(label_text, (ImVec2){0, 0})) {
        game_key(game, key);
    }
}

static void draw_controls(Game* game) {
    igSetNextWindowPos((ImVec2){12, 12}, ImGuiCond_Always, (ImVec2){0, 0});
    ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse;
    if(igBegin("Mechanics", NULL, flags)) {
        control(game->view == VIEW_SHOT ? "Arena [Tab]" : "Wall test [Tab]", game, SDLK_TAB);
        igSameLine(0, -1);
        control("Discrete [1]", game, SDLK_1);
        igSameLine(0, -1);
        control("CCD [2]", game, SDLK_2);
        igSameLine(0, -1);
        control("Multi rate [3]", game, SDLK_3);
        const char* action = game->view == VIEW_SHOT ? "Run [Space]" :
                             game->paused ? "Resume [Space]" : "Pause [Space]";
        control(action, game, SDLK_SPACE);
        igSameLine(0, -1);
        b32 disable_step = !game->paused || (game->view == VIEW_SHOT && game->ticks > 0);
        igBeginDisabled(disable_step);
        if(disable_step) {
            igPushStyleColor_Vec4(ImGuiCol_Text, igGetStyle()->Colors[ImGuiCol_TextDisabled]);
        }
        control("Step [N]", game, SDLK_N);
        if(disable_step) {
            igPopStyleColor(1);
        }
        igEndDisabled();
        igSameLine(0, -1);
        control("Reset [R]", game, SDLK_R);
    }
    igEnd();
}

b32 graphics_init(SDL_Window* window, SDL_Renderer* renderer) {
    igCreateContext(NULL);
    igGetIO_Nil()->IniFilename = NULL;
    graphics_style();
    if(window && !ImGui_ImplSDL3_InitForSDLRenderer(window, renderer)) {
        igDestroyContext(NULL);
        return FALSE;
    }
    if(!ImGui_ImplSDLRenderer3_Init(renderer)) {
        if(window) {
            ImGui_ImplSDL3_Shutdown();
        }
        igDestroyContext(NULL);
        return FALSE;
    }
    return TRUE;
}

void graphics_event(const SDL_Event* event) {
    ImGui_ImplSDL3_ProcessEvent(event);
}

void graphics_shutdown(b32 interactive) {
    ImGui_ImplSDLRenderer3_Shutdown();
    if(interactive) {
        ImGui_ImplSDL3_Shutdown();
    }
    igDestroyContext(NULL);
}

void game_render(SDL_Renderer* renderer, Game* game, b32 interactive) {
    ImGuiIO* io = igGetIO_Nil();
    ImGui_ImplSDLRenderer3_NewFrame();
    if(interactive) {
        ImGui_ImplSDL3_NewFrame();
    } else {
        io->DisplaySize = (ImVec2){SCREEN_WIDTH, SCREEN_HEIGHT};
        io->DeltaTime = (f32)PHYSICS_DT;
    }
    igNewFrame();
    draw_controls(game);

    f32 scale = fminf(io->DisplaySize.x / SCREEN_WIDTH, io->DisplaySize.y / SCREEN_HEIGHT);
    Canvas canvas = {
        .draw = igGetBackgroundDrawList_Nil(),
        .scale = scale,
        .origin = {(io->DisplaySize.x - SCREEN_WIDTH * scale) / 2.0f, 112.0f * (1.0f - scale)}
    };
    if(game->view == VIEW_SHOT) {
        draw_shot(&canvas, game);
    } else {
        draw_arena(&canvas, game);
    }
    igRender();
    SDL_SetRenderDrawColor(renderer, INK_BLACK, INK_BLACK, INK_BLACK, 255);
    SDL_RenderClear(renderer);
    ImGui_ImplSDLRenderer3_RenderDrawData(igGetDrawData(), renderer);
}
