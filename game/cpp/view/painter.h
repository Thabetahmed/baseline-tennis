#pragma once
#include "util.h"
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <functional>

/// A 2D canvas that lives on a surface in the 3D world: scoreboards, advertising, painted court lettering, scuff marks.
class Painter : public Control {
	GDCLASS(Painter, Control)

public:
	std::function<void(Painter *)> paint;
	Ref<Font> bold, semi;
	SubViewport *view = nullptr;

	/// keep = true never wipes the canvas, so marks build up.
	static Painter *make(Node *parent, Vector2i size, bool keep, std::function<void(Painter *)> fn);
	void refresh();
	void wipe();
	Ref<Texture2D> texture() const { return view->get_texture(); }
	float text(Vector2 p, const String &s, int size, Color c, int align = 0, bool heavy = true);
	void _draw() override;

protected:
	static void _bind_methods() {}
};
