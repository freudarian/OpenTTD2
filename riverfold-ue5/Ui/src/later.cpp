// Riverfold: finding again what was clicked.
#include "rvui/later.h"

namespace rvui {

Clicked WhereIs(const Sheet &sheet, const Button *button, const Act *act)
{
	Clicked on;
	auto put = [&](size_t part, const Row &row) {
		on.part = int32_t(part); on.row = row.key;
		for (const Row &r : sheet.parts[part].rows) { if (&r == &row) break; on.same += r.key == row.key; }
	};
	for (size_t i = 0; i < sheet.parts.size(); i++) {
		const Part &p = sheet.parts[i];
		if (button) for (const Button &b : p.buttons) if (&b == button) { on.button = b.id; return on; }
		for (const Row &r : p.rows) {
			const bool strip = p.kind == Part::Kind::Strip;
			if (button) for (const Button &b : r.buttons) if (&b == button) { on.button = b.id; put(i, r); return on; }
			if (!act) continue;
			if (r.act && &*r.act == act) { put(i, r); return on; }
			for (size_t c = 0; c < r.cells.size(); c++) if (r.cells[c].act && &*r.cells[c].act == act) { put(i, r); on.cell = strip ? r.cells[c].key : c + 1; return on; }
		}
	}
	return on;
}

std::optional<Act> Again(const Sheet &now, const Clicked &on, const Given &given)
{
	if (now.gone || !on) return {};
	auto press = [&](const Button &b) { return b.enabled ? std::optional<Act>(b.Do(given)) : std::nullopt; };
	if (on.row == NO_ROW) {
		for (const Part &p : now.parts) for (const Button &b : p.buttons) if (b.id == on.button) return press(b);
		return {};
	}
	if (on.part < 0 || size_t(on.part) >= now.parts.size()) return {};
	const Part &p = now.parts[size_t(on.part)];
	int32_t above = 0;
	for (const Row &r : p.rows) if (r.key == on.row && above++ == on.same) {
		if (on.button) { for (const Button &b : r.buttons) if (b.id == on.button) return press(b); return {}; }
		if (!on.cell) return r.act;
		for (size_t c = 0; c < r.cells.size(); c++) if ((p.kind == Part::Kind::Strip ? r.cells[c].key : c + 1) == on.cell) return r.cells[c].act;
		return {};
	}
	return {};
}

} // namespace rvui
