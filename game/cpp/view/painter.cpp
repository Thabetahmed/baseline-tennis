#include "painter.h"

Painter *Painter::make(Node *parent, Vector2i size, bool keep, std::function<void(Painter *)> fn) {
	SubViewport *v = memnew(SubViewport);
	v->set_size(size);
	v->set_disable_3d(true);
	v->set_transparent_background(keep);
	v->set_clear_mode(keep ? SubViewport::CLEAR_MODE_ONCE : SubViewport::CLEAR_MODE_ALWAYS);
	v->set_update_mode(SubViewport::UPDATE_ONCE);
	parent->add_child(v);
	Painter *p = memnew(Painter);
	p->view = v;
	p->paint = fn;
	p->bold = ResourceLoader::get_singleton()->load("res://fonts/BarlowCondensed-ExtraBoldItalic.ttf");
	p->semi = ResourceLoader::get_singleton()->load("res://fonts/BarlowCondensed-SemiBold.ttf");
	p->set_size(Vector2(size));
	v->add_child(p);
	return p;
}

void Painter::refresh() {
	queue_redraw();
	view->set_update_mode(SubViewport::UPDATE_ONCE);
}

void Painter::wipe() {
	view->set_clear_mode(SubViewport::CLEAR_MODE_ONCE);
	refresh();
}

float Painter::text(Vector2 p, const String &s, int size, Color c, int align, bool heavy) {
	const Ref<Font> &f = heavy ? bold : semi;
	float w = f->get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, size).x;
	draw_string(f, Vector2(p.x - (align == 1 ? w / 2 : (align == 2 ? w : 0)), p.y + size * .36f), s, HORIZONTAL_ALIGNMENT_LEFT, -1, size, c);
	return w;
}

void Painter::_draw() {
	if (paint && bold.is_valid()) paint(this);
}
