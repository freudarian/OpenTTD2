// Riverfold: draws the pages of page.h: one picture with all panels, icons and letters (the atlas), and rectangles that take pieces from it. Without Unreal, but with the pictures of rvart.
// So the game draws a whole window in a few calls, whatever is in it. See Docs/page.md.
//
//     atlas.Begin(3);                               // Once in a frame: at most 3 ms for new icons.
//     Mesh mesh = atlas.Weave(page);                // When the page is new, and again while !mesh.whole or mesh.turn != atlas.Turn().
//     for (Area a : atlas.Dirty()) ...              // After all Weaves of this frame: copy these parts of Pixels() to the texture.
//     for (const Stroke &s : mesh.strokes) ...      // Quads with that texture, or one picture of its own.
#pragma once
#include "rvui/page.h"
#include <memory>

namespace rvui {

/** One rectangle, in whole pixels from the corner of the window. u to vh: which part of the atlas, in pixels of it. Always drawn white, with this alpha. */
struct Quad { float x, y, w, h, u, v, uw, vh, alpha; };
/** The order of drawing. */
struct Stroke {
	int32_t from = 0, count = 0;           ///< Quads.
	int32_t piece = -1;                    ///< Or this item of the page: a Face, Picture, Story, Graph or View, which has a texture of its own.
	float x = 0, y = 0, w = 0, h = 0;      ///< Where it is, in pixels. What lies outside the body is cut off already,
	float u = 0, v = 0, uw = 1, vh = 1;    ///< and this is the part of the picture that is left, from 0 to 1.
};
struct Mesh {
	std::vector<Quad> quads;
	std::vector<Stroke> strokes;
	bool whole = false;                    ///< Not whole: some icons come later. Weave again in the next frame.
	uint32_t turn = 0;                     ///< Of the atlas. An older one shows wrong pieces.
};
struct Area { int x0 = 0, y0 = 0, x1 = 0, y1 = 0; };

class Atlas : public Kit {
public:
	explicit Atlas(int side = 2048);
	~Atlas() override;
	/** Pixels for one unit, and light or dark. May change at any time: weave the pages again. */
	void Set(double scale, rv::art::Mood mood);
	/** For letters that Nunito has not, such as Chinese ones: a whole TrueType file, which must stay in memory. False: not usable. */
	bool AddFont(const uint8_t *file, size_t size);
	/** At the start of a frame. When the atlas was full, it starts again empty here. */
	void Begin(double milliseconds = 3);
	Mesh Weave(const Page &page);
	/** Draws one of the usual icons ahead of time, when there is a moment. False: all of them are there. */
	bool Ahead();
	int Side() const;
	const uint8_t *Pixels() const;         ///< RGBA, sRGB, alpha not multiplied.
	std::vector<Area> Dirty();             ///< What changed since the last call.
	uint32_t Turn() const;
	double Full() const;                   ///< 0 to 1.

	double Wide(const std::string &text, double size, bool head) override;
	const rv::art::GraphPicture *Graph(const rv::art::GraphArt &art, double wide, double high) override;
	double Scale() const override;
	rv::art::Mood Mood() const;
	/** The colour of an ink, sRGB. For things that the game draws itself. */
	uint32_t ColourOf(Ink ink, int32_t paint = -1, int32_t rgb = 0) const;
	uint32_t Ground(rv::art::Skin skin, int32_t paint = -1); ///< The colour in the middle of a panel, with its alpha in the highest byte.
	bool Has(uint32_t letter) const;
private:
	struct Inside;
	std::unique_ptr<Inside> in;
};
/** The texture of a graph is as large as this in pixels. */
void SizeOf(const Element &piece, double scale, int &width, int &height);

} // namespace rvui
