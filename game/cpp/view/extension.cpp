#include "game.h"
#include "painter.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>

static void init(ModuleInitializationLevel level) {
	if (level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
	GDREGISTER_CLASS(Painter);
	GDREGISTER_CLASS(Hud);
	GDREGISTER_CLASS(TennisGame);
}
static void deinit(ModuleInitializationLevel) {}

#if defined(__linux__) && defined(__clang__)
/// Zig leaves out the start-up code that normally cleans up when a library closes. Without this the game crashes on quitting.
extern "C" {
extern void *__dso_handle __attribute__((visibility("hidden")));
void __cxa_finalize(void *);
}
__attribute__((destructor)) static void clean_up() { __cxa_finalize(&__dso_handle); }
#endif

extern "C" GDExtensionBool GDE_EXPORT baseline_init(GDExtensionInterfaceGetProcAddress get_proc, GDExtensionClassLibraryPtr lib, GDExtensionInitialization *init_data) {
	GDExtensionBinding::InitObject obj(get_proc, lib, init_data);
	obj.register_initializer(init);
	obj.register_terminator(deinit);
	obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
	return obj.init();
}
