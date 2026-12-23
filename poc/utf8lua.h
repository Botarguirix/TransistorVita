// La tabla utf8 que piden los guiones (len, sub, byte), en C: en Lua, un texto largo de terminal tardaba tanto en la consola que saltaba el limite de tiempo
#pragma once
static size_t u8Pos(const char* s, size_t n, long i) { long c = 0; for (size_t k = 0; k < n; k++) if (((unsigned char)s[k] & 0xC0) != 0x80 && ++c == i) return k; return n; }      // byte donde empieza la letra i (desde 1)
static long u8Cuenta(const char* s, size_t n) { long c = 0; for (size_t k = 0; k < n; k++) c += ((unsigned char)s[k] & 0xC0) != 0x80; return c; }
static int fU8Len(lua_State* l) { size_t n; const char* s = luaL_checklstring(l, 1, &n); lua_pushinteger(l, u8Cuenta(s, n)); return 1; }
static int fU8Sub(lua_State* l) {
    size_t n; const char* s = luaL_checklstring(l, 1, &n); long c = u8Cuenta(s, n), i = (long)luaL_checkinteger(l, 2), j = (long)luaL_optinteger(l, 3, c);
    if (i < 0) i = c + i + 1; if (j < 0) j = c + j + 1; if (i < 1) i = 1; if (j > c) j = c; if (i > j) { lua_pushliteral(l, ""); return 1; }
    size_t a = u8Pos(s, n, i), b = u8Pos(s, n, j + 1); lua_pushlstring(l, s + a, b - a); return 1; }
static int fU8Byte(lua_State* l) {
    size_t n; const char* s = luaL_checklstring(l, 1, &n); long c = u8Cuenta(s, n), i = (long)luaL_optinteger(l, 2, 1); if (i < 0) i = c + i + 1; if (i < 1 || i > c) { lua_pushnil(l); return 1; }
    size_t a = u8Pos(s, n, i), b = u8Pos(s, n, i + 1); unsigned v = (unsigned char)s[a]; if (v >= 128) { v &= (1u << (7 - (b - a))) - 1; for (size_t k = a + 1; k < b; k++) v = v * 64 + ((unsigned char)s[k] & 63); }
    lua_pushinteger(l, (lua_Integer)v); return 1; }
static void u8Registra(lua_State* l) { lua_newtable(l); lua_pushcfunction(l, fU8Len); lua_setfield(l, -2, "len"); lua_pushcfunction(l, fU8Sub); lua_setfield(l, -2, "sub"); lua_pushcfunction(l, fU8Byte); lua_setfield(l, -2, "byte"); lua_setglobal(l, "utf8"); }
