/* AnnoeuLan Edition - the colours of all menus and of the HUD */
#ifndef GAME_CLIENT_AE_THEME_H
#define GAME_CLIENT_AE_THEME_H

#include <base/math.h>
#include <base/vmath.h>

static const vec4 AE_COLOR_ACCENT(1.0f, 0.78f, 0.13f, 1.0f); // the yellow of the logo
static const vec4 AE_COLOR_BUTTON(0.16f, 0.27f, 0.43f, 0.92f);
static const vec4 AE_COLOR_FIELD(0.01f, 0.04f, 0.09f, 0.42f); // rows and boxes on a panel
static const vec4 AE_COLOR_LINE(1.0f, 1.0f, 1.0f, 0.10f);
static const vec4 AE_COLOR_GREEN(0.17f, 0.62f, 0.25f, 0.95f);
static const vec4 AE_COLOR_RED(0.76f, 0.18f, 0.16f, 0.92f);
static const vec4 AE_COLOR_DARKTEXT(0.07f, 0.09f, 0.14f, 1.0f);

// Light on the premultiplied textures: colours with little alpha are nearly additive, so light and
// objects go in one batch. The alpha can't be 0, the renderer skips such pixels
static const float AE_LIGHT_ALPHA = 0.20f;

// background of a page, takes the value of cl_menu_alpha
inline vec4 AePanelColor(int MenuAlpha) { return vec4(0.05f, 0.11f, 0.20f, 0.60f+0.4f*clamp(MenuAlpha/75.0f, 0.0f, 1.0f)); }

// dark text on bright buttons
inline bool AeIsBright(vec4 Color) { return (Color.r*0.30f+Color.g*0.59f+Color.b*0.11f)*Color.a > 0.52f; }

// smooth start and end for animations, t from 0 to 1
inline float AeSmooth(float t) { t = clamp(t, 0.0f, 1.0f); return t*t*(3.0f-2.0f*t); }

// the teams of a tournament, other colours than the red and blue side
inline vec4 AeTeamColor(int Team, float Alpha=1.0f)
{
	return Team == 0 ? vec4(0.95f, 0.50f, 0.12f, Alpha) : Team == 1 ? vec4(0.32f, 0.72f, 0.24f, Alpha) : Team == 2 ? vec4(0.62f, 0.40f, 0.86f, Alpha) : vec4(0.98f, 0.84f, 0.24f, Alpha);
}

// free, red, blue, contested (AEZONE_*)
inline vec3 AeZoneColor(int State)
{
	return State == 1 ? vec3(1.0f, 0.30f, 0.28f) : State == 2 ? vec3(0.33f, 0.58f, 1.0f) : State == 3 ? vec3(1.0f, 0.78f, 0.13f) : vec3(0.92f, 0.95f, 1.0f);
}

#endif
