/* input-keys.h - written by gen-config.py: what each control of waterbox.config
 * sends to SDL, in waterbox.config's order. */
#ifndef H2_INPUT_KEYS_H
#define H2_INPUT_KEYS_H

#include <SDL.h>

enum { H2_CTRL_MOUSE, H2_CTRL_WHEEL, H2_CTRL_KEY };
struct h2_control { int kind; int code; int sym; int scancode; };

static const struct h2_control k_controls[H2_BTN_COUNT] = {
	{ H2_CTRL_MOUSE, SDL_BUTTON_LEFT, 0, 0 }, /* Mouse Left Button */
	{ H2_CTRL_MOUSE, SDL_BUTTON_RIGHT, 0, 0 }, /* Mouse Right Button */
	{ H2_CTRL_MOUSE, SDL_BUTTON_MIDDLE, 0, 0 }, /* Mouse Middle Button */
	{ H2_CTRL_WHEEL, 1, 0, 0 }, /* Mouse Wheel Up */
	{ H2_CTRL_WHEEL, -1, 0, 0 }, /* Mouse Wheel Down */
	{ H2_CTRL_KEY, 0, SDLK_ESCAPE, SDL_SCANCODE_ESCAPE }, /* Key Escape */
	{ H2_CTRL_KEY, 0, SDLK_F1, SDL_SCANCODE_F1 }, /* Key F1 */
	{ H2_CTRL_KEY, 0, SDLK_F2, SDL_SCANCODE_F2 }, /* Key F2 */
	{ H2_CTRL_KEY, 0, SDLK_F3, SDL_SCANCODE_F3 }, /* Key F3 */
	{ H2_CTRL_KEY, 0, SDLK_F4, SDL_SCANCODE_F4 }, /* Key F4 */
	{ H2_CTRL_KEY, 0, SDLK_F5, SDL_SCANCODE_F5 }, /* Key F5 */
	{ H2_CTRL_KEY, 0, SDLK_F6, SDL_SCANCODE_F6 }, /* Key F6 */
	{ H2_CTRL_KEY, 0, SDLK_F7, SDL_SCANCODE_F7 }, /* Key F7 */
	{ H2_CTRL_KEY, 0, SDLK_F8, SDL_SCANCODE_F8 }, /* Key F8 */
	{ H2_CTRL_KEY, 0, SDLK_F9, SDL_SCANCODE_F9 }, /* Key F9 */
	{ H2_CTRL_KEY, 0, SDLK_F10, SDL_SCANCODE_F10 }, /* Key F10 */
	{ H2_CTRL_KEY, 0, SDLK_F11, SDL_SCANCODE_F11 }, /* Key F11 */
	{ H2_CTRL_KEY, 0, SDLK_F12, SDL_SCANCODE_F12 }, /* Key F12 */
	{ H2_CTRL_KEY, 0, SDLK_PRINTSCREEN, SDL_SCANCODE_PRINTSCREEN }, /* Key PrintScreen */
	{ H2_CTRL_KEY, 0, SDLK_BACKQUOTE, SDL_SCANCODE_GRAVE }, /* Key Grave */
	{ H2_CTRL_KEY, 0, SDLK_1, SDL_SCANCODE_1 }, /* Key 1 */
	{ H2_CTRL_KEY, 0, SDLK_2, SDL_SCANCODE_2 }, /* Key 2 */
	{ H2_CTRL_KEY, 0, SDLK_3, SDL_SCANCODE_3 }, /* Key 3 */
	{ H2_CTRL_KEY, 0, SDLK_4, SDL_SCANCODE_4 }, /* Key 4 */
	{ H2_CTRL_KEY, 0, SDLK_5, SDL_SCANCODE_5 }, /* Key 5 */
	{ H2_CTRL_KEY, 0, SDLK_6, SDL_SCANCODE_6 }, /* Key 6 */
	{ H2_CTRL_KEY, 0, SDLK_7, SDL_SCANCODE_7 }, /* Key 7 */
	{ H2_CTRL_KEY, 0, SDLK_8, SDL_SCANCODE_8 }, /* Key 8 */
	{ H2_CTRL_KEY, 0, SDLK_9, SDL_SCANCODE_9 }, /* Key 9 */
	{ H2_CTRL_KEY, 0, SDLK_0, SDL_SCANCODE_0 }, /* Key 0 */
	{ H2_CTRL_KEY, 0, SDLK_MINUS, SDL_SCANCODE_MINUS }, /* Key Minus */
	{ H2_CTRL_KEY, 0, SDLK_EQUALS, SDL_SCANCODE_EQUALS }, /* Key Equals */
	{ H2_CTRL_KEY, 0, SDLK_BACKSPACE, SDL_SCANCODE_BACKSPACE }, /* Key Backspace */
	{ H2_CTRL_KEY, 0, SDLK_TAB, SDL_SCANCODE_TAB }, /* Key Tab */
	{ H2_CTRL_KEY, 0, SDLK_q, SDL_SCANCODE_Q }, /* Key Q */
	{ H2_CTRL_KEY, 0, SDLK_w, SDL_SCANCODE_W }, /* Key W */
	{ H2_CTRL_KEY, 0, SDLK_e, SDL_SCANCODE_E }, /* Key E */
	{ H2_CTRL_KEY, 0, SDLK_r, SDL_SCANCODE_R }, /* Key R */
	{ H2_CTRL_KEY, 0, SDLK_t, SDL_SCANCODE_T }, /* Key T */
	{ H2_CTRL_KEY, 0, SDLK_y, SDL_SCANCODE_Y }, /* Key Y */
	{ H2_CTRL_KEY, 0, SDLK_u, SDL_SCANCODE_U }, /* Key U */
	{ H2_CTRL_KEY, 0, SDLK_i, SDL_SCANCODE_I }, /* Key I */
	{ H2_CTRL_KEY, 0, SDLK_o, SDL_SCANCODE_O }, /* Key O */
	{ H2_CTRL_KEY, 0, SDLK_p, SDL_SCANCODE_P }, /* Key P */
	{ H2_CTRL_KEY, 0, SDLK_LEFTBRACKET, SDL_SCANCODE_LEFTBRACKET }, /* Key LeftBracket */
	{ H2_CTRL_KEY, 0, SDLK_RIGHTBRACKET, SDL_SCANCODE_RIGHTBRACKET }, /* Key RightBracket */
	{ H2_CTRL_KEY, 0, SDLK_BACKSLASH, SDL_SCANCODE_BACKSLASH }, /* Key Backslash */
	{ H2_CTRL_KEY, 0, SDLK_a, SDL_SCANCODE_A }, /* Key A */
	{ H2_CTRL_KEY, 0, SDLK_s, SDL_SCANCODE_S }, /* Key S */
	{ H2_CTRL_KEY, 0, SDLK_d, SDL_SCANCODE_D }, /* Key D */
	{ H2_CTRL_KEY, 0, SDLK_f, SDL_SCANCODE_F }, /* Key F */
	{ H2_CTRL_KEY, 0, SDLK_g, SDL_SCANCODE_G }, /* Key G */
	{ H2_CTRL_KEY, 0, SDLK_h, SDL_SCANCODE_H }, /* Key H */
	{ H2_CTRL_KEY, 0, SDLK_j, SDL_SCANCODE_J }, /* Key J */
	{ H2_CTRL_KEY, 0, SDLK_k, SDL_SCANCODE_K }, /* Key K */
	{ H2_CTRL_KEY, 0, SDLK_l, SDL_SCANCODE_L }, /* Key L */
	{ H2_CTRL_KEY, 0, SDLK_SEMICOLON, SDL_SCANCODE_SEMICOLON }, /* Key Semicolon */
	{ H2_CTRL_KEY, 0, SDLK_QUOTE, SDL_SCANCODE_APOSTROPHE }, /* Key Quote */
	{ H2_CTRL_KEY, 0, SDLK_RETURN, SDL_SCANCODE_RETURN }, /* Key Enter */
	{ H2_CTRL_KEY, 0, SDLK_LSHIFT, SDL_SCANCODE_LSHIFT }, /* Key LeftShift */
	{ H2_CTRL_KEY, 0, SDLK_z, SDL_SCANCODE_Z }, /* Key Z */
	{ H2_CTRL_KEY, 0, SDLK_x, SDL_SCANCODE_X }, /* Key X */
	{ H2_CTRL_KEY, 0, SDLK_c, SDL_SCANCODE_C }, /* Key C */
	{ H2_CTRL_KEY, 0, SDLK_v, SDL_SCANCODE_V }, /* Key V */
	{ H2_CTRL_KEY, 0, SDLK_b, SDL_SCANCODE_B }, /* Key B */
	{ H2_CTRL_KEY, 0, SDLK_n, SDL_SCANCODE_N }, /* Key N */
	{ H2_CTRL_KEY, 0, SDLK_m, SDL_SCANCODE_M }, /* Key M */
	{ H2_CTRL_KEY, 0, SDLK_COMMA, SDL_SCANCODE_COMMA }, /* Key Comma */
	{ H2_CTRL_KEY, 0, SDLK_PERIOD, SDL_SCANCODE_PERIOD }, /* Key Period */
	{ H2_CTRL_KEY, 0, SDLK_SLASH, SDL_SCANCODE_SLASH }, /* Key Slash */
	{ H2_CTRL_KEY, 0, SDLK_RSHIFT, SDL_SCANCODE_RSHIFT }, /* Key RightShift */
	{ H2_CTRL_KEY, 0, SDLK_LCTRL, SDL_SCANCODE_LCTRL }, /* Key LeftCtrl */
	{ H2_CTRL_KEY, 0, SDLK_LALT, SDL_SCANCODE_LALT }, /* Key LeftAlt */
	{ H2_CTRL_KEY, 0, SDLK_SPACE, SDL_SCANCODE_SPACE }, /* Key Space */
	{ H2_CTRL_KEY, 0, SDLK_RALT, SDL_SCANCODE_RALT }, /* Key RightAlt */
	{ H2_CTRL_KEY, 0, SDLK_RCTRL, SDL_SCANCODE_RCTRL }, /* Key RightCtrl */
	{ H2_CTRL_KEY, 0, SDLK_HOME, SDL_SCANCODE_HOME }, /* Key Home */
	{ H2_CTRL_KEY, 0, SDLK_PAGEUP, SDL_SCANCODE_PAGEUP }, /* Key PageUp */
	{ H2_CTRL_KEY, 0, SDLK_DELETE, SDL_SCANCODE_DELETE }, /* Key Delete */
	{ H2_CTRL_KEY, 0, SDLK_END, SDL_SCANCODE_END }, /* Key End */
	{ H2_CTRL_KEY, 0, SDLK_PAGEDOWN, SDL_SCANCODE_PAGEDOWN }, /* Key PageDown */
	{ H2_CTRL_KEY, 0, SDLK_UP, SDL_SCANCODE_UP }, /* Key Up */
	{ H2_CTRL_KEY, 0, SDLK_LEFT, SDL_SCANCODE_LEFT }, /* Key Left */
	{ H2_CTRL_KEY, 0, SDLK_DOWN, SDL_SCANCODE_DOWN }, /* Key Down */
	{ H2_CTRL_KEY, 0, SDLK_RIGHT, SDL_SCANCODE_RIGHT }, /* Key Right */
	{ H2_CTRL_KEY, 0, SDLK_KP_DIVIDE, SDL_SCANCODE_KP_DIVIDE }, /* Key KeyPadDivide */
	{ H2_CTRL_KEY, 0, SDLK_KP_MULTIPLY, SDL_SCANCODE_KP_MULTIPLY }, /* Key KeyPadMultiply */
	{ H2_CTRL_KEY, 0, SDLK_KP_MINUS, SDL_SCANCODE_KP_MINUS }, /* Key KeyPadMinus */
	{ H2_CTRL_KEY, 0, SDLK_KP_7, SDL_SCANCODE_KP_7 }, /* Key KeyPad7 */
	{ H2_CTRL_KEY, 0, SDLK_KP_8, SDL_SCANCODE_KP_8 }, /* Key KeyPad8 */
	{ H2_CTRL_KEY, 0, SDLK_KP_9, SDL_SCANCODE_KP_9 }, /* Key KeyPad9 */
	{ H2_CTRL_KEY, 0, SDLK_KP_PLUS, SDL_SCANCODE_KP_PLUS }, /* Key KeyPadPlus */
	{ H2_CTRL_KEY, 0, SDLK_KP_4, SDL_SCANCODE_KP_4 }, /* Key KeyPad4 */
	{ H2_CTRL_KEY, 0, SDLK_KP_5, SDL_SCANCODE_KP_5 }, /* Key KeyPad5 */
	{ H2_CTRL_KEY, 0, SDLK_KP_6, SDL_SCANCODE_KP_6 }, /* Key KeyPad6 */
	{ H2_CTRL_KEY, 0, SDLK_KP_1, SDL_SCANCODE_KP_1 }, /* Key KeyPad1 */
	{ H2_CTRL_KEY, 0, SDLK_KP_2, SDL_SCANCODE_KP_2 }, /* Key KeyPad2 */
	{ H2_CTRL_KEY, 0, SDLK_KP_3, SDL_SCANCODE_KP_3 }, /* Key KeyPad3 */
	{ H2_CTRL_KEY, 0, SDLK_KP_ENTER, SDL_SCANCODE_KP_ENTER }, /* Key KeyPadEnter */
	{ H2_CTRL_KEY, 0, SDLK_KP_0, SDL_SCANCODE_KP_0 }, /* Key KeyPad0 */
	{ H2_CTRL_KEY, 0, SDLK_KP_PERIOD, SDL_SCANCODE_KP_PERIOD }, /* Key KeyPadPeriod */
};

#endif
