/****************************************************************************
 * libgui
 * Daryl Borth 2026
 * GuiTextRenderer.cpp
 ***************************************************************************/

#include "GuiTextRenderer.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cwchar>
#include <new>
#include FT_MODULE_H
#include FT_OUTLINE_H
#include FT_SYSTEM_H

GuiTextRenderer* fontSystem;

GlyphData GuiTextRenderer::missingGlyph;
uint32_t GuiTextRenderer::metricsGeneration = 0;

// FT_Init_FreeType() registers every font driver and renderer FreeType was
// built with, and because those are reached through function-pointer tables the
// linker has to keep all of them (about 600 KB) even though only one font is
// ever loaded. Register just the modules that font needs instead, using the
// same module classes FreeType's own ftinit.c does. They are declared as
// opaque data because their real types live in FreeType's internal headers;
// all that is needed is their address.
//
// This is enough for a TrueType font that has hinting instructions and a
// Unicode cmap, which is what the bundled font is. A font without instructions
// would also want autofit_module_class (otherwise it renders unhinted), and one
// without a Unicode cmap would want psnames_module_class.
//
// A FreeType shared library from the system (the Linux build, which defines LIBGUI_SYSTEM_FREETYPE)
// keeps its module classes private, so they cannot be reached this way. FT_Init_FreeType() is used
// instead: the library is shared with every other program, so what it carries costs this one nothing.
#ifndef LIBGUI_SYSTEM_FREETYPE
extern "C" {
	extern const unsigned char tt_driver_class[];
	extern const unsigned char sfnt_module_class[];
	extern const unsigned char ft_smooth_renderer_class[];
}
#endif

namespace {
	// Hinting on: with the truetype driver this aligns outlines to pixel rows only,
	// which sharpens small text without changing its spacing. Needs a hinted font
	const FT_Int32 GLYPH_LOAD_FLAGS = FT_LOAD_DEFAULT;

#ifdef LIBGUI_SYSTEM_FREETYPE
	FT_Library createFreeTypeLibrary()
	{
		FT_Library library = nullptr;
		return FT_Init_FreeType(&library) == 0 ? library : nullptr;
	}
#else
	void* ftAlloc(FT_Memory, long size) { return std::malloc(size); }
	void ftFree(FT_Memory, void* block) { std::free(block); }
	void* ftRealloc(FT_Memory, long, long newSize, void* block) { return std::realloc(block, newSize); }

	// Must outlive the library, so it is static
	FT_MemoryRec_ ftMemory = { nullptr, ftAlloc, ftFree, ftRealloc };

	FT_Library createFreeTypeLibrary()
	{
		FT_Library library = nullptr;
		if (FT_New_Library(&ftMemory, &library) != 0)
			return nullptr;

		if (FT_Add_Module(library, reinterpret_cast<const FT_Module_Class*>(tt_driver_class)) != 0 ||
		    FT_Add_Module(library, reinterpret_cast<const FT_Module_Class*>(sfnt_module_class)) != 0 ||
		    FT_Add_Module(library, reinterpret_cast<const FT_Module_Class*>(ft_smooth_renderer_class)) != 0)
		{
			FT_Done_Library(library);
			return nullptr;
		}
		return library;
	}
#endif

	// Converts an already->>6-shifted FreeType value (in physical/rasterized
	// pixels) back down to the design-pixel units
	inline int16_t ToDesignPixels(int v, float scale)
	{
		return scale == 1.0f ? (int16_t)v : (int16_t)std::lround(v / scale);
	}

	// A FreeType 26.6 value (physical pixels) as 26.6 design pixels, keeping the fraction
	inline int ToPenUnits(long v26_6, float scale)
	{
		return scale == 1.0f ? (int)v26_6 : (int)std::lround(v26_6 / scale);
	}

	// Physical pixels as fractional design pixels
	inline float ToDesignF(int v, float scale)
	{
		return scale == 1.0f ? (float)v : v / scale;
	}
}

GuiTextRenderer::GuiTextRenderer(const uint8_t* fontBuffer, FT_Long bufferSize, GlyphRenderer* glyphRenderer, float scaleX_, float scaleY_)
    : currentPixelSize(0), renderer(glyphRenderer), scaleX(scaleX_), scaleY(scaleY_ > 0.0f ? scaleY_ : scaleX_)
{
	++metricsGeneration;
	ftLibrary = createFreeTypeLibrary();
	FT_New_Memory_Face(ftLibrary, (FT_Byte*)fontBuffer, bufferSize, 0, &ftFace);
	ftKerningEnabled = ftFace && FT_HAS_KERNING(ftFace);
}

GuiTextRenderer::~GuiTextRenderer() {
	unloadFont();
	if (ftFace) FT_Done_Face(ftFace);
	if (ftLibrary) FT_Done_Library(ftLibrary);
}

void GuiTextRenderer::unloadFont() {
	while (sizeTables) {
		SizeTable* next = sizeTables->next;
		freeSize(sizeTables);
		sizeTables = next;
	}
	current = nullptr;
	++metricsGeneration;
}

void GuiTextRenderer::setPixelSize(int16_t pixelSize) {
	if (currentPixelSize != pixelSize) {
		currentPixelSize = pixelSize;
		current = nullptr;
		// currentPixelSize (and every size callers pass in/read back) stays
		// in design units - FreeType is asked to rasterize at the size that
		// has on screen, which is narrower than it is tall where pixels are
		// wide. At 72 dpi a char size in 26.6 is a size in pixels.
		FT_Set_Char_Size(ftFace, (FT_F26Dot6)std::lround(currentPixelSize * scaleX * 64.0f),
			(FT_F26Dot6)std::lround(currentPixelSize * scaleY * 64.0f), 72, 72);
	}
}

// --- Caching Engine ---

GuiTextRenderer::SizeTable* GuiTextRenderer::findSize(int16_t pixelSize) {
	for (SizeTable* t = sizeTables; t; t = t->next)
		if (t->pixelSize == pixelSize) return t;

	SizeTable* t = static_cast<SizeTable*>(std::calloc(1, sizeof(SizeTable))); // all zero: nothing cached yet
	if (!t) return nullptr;
	t->pixelSize = pixelSize;
	t->next = sizeTables;
	sizeTables = t;
	return t;
}

void GuiTextRenderer::freeSize(SizeTable* table) {
	bool newest = true;
	while (GlyphChunk* chunk = table->chunks) {
		table->chunks = chunk->next;
		const int used = newest ? table->chunkUsed : (int)GLYPHS_PER_CHUNK;
		newest = false;
		for (int i = 0; i < used; ++i) {
			GlyphData* g = chunk->at(i);
			for (GlyphBitmap& b : g->phase)
				if (b.texture) renderer->destroyTexture(b.texture); // Delegate to injected renderer
		}
		std::free(chunk);
	}
	std::free(table->wide);
	std::free(table);
}

// The cached entry for a character: its record, &missingGlyph, or null if it has not been looked up yet
GlyphData* GuiTextRenderer::find(SizeTable* table, wchar_t charCode) {
	if ((uint32_t)charCode < 256) return table->fast[charCode];
	if (!table->wide) return nullptr;

	const uint32_t mask = table->wideCap - 1;
	uint32_t i = (((uint32_t)charCode * 2654435761u) >> 16) & mask;
	while (table->wide[i].glyph) {
		if (table->wide[i].code == charCode) return table->wide[i].glyph;
		i = (i + 1) & mask;
	}
	return nullptr;
}

// Makes sure one more character above 255 can be stored (the table is kept at most half full)
bool GuiTextRenderer::reserveWide(SizeTable* table) {
	if (table->wide && (uint32_t)(table->wideCount + 1) * 2 <= table->wideCap) return true;

	const uint32_t newCap = table->wide ? (uint32_t)table->wideCap * 2 : 32;
	if (newCap > 0x8000) return false; // far more than any font here has; stop rather than overflow the counters
	WideEntry* grown = static_cast<WideEntry*>(std::calloc(newCap, sizeof(WideEntry)));
	if (!grown) return false;

	const uint32_t mask = newCap - 1;
	for (uint32_t k = 0; k < table->wideCap; ++k) {
		if (!table->wide[k].glyph) continue;
		uint32_t i = (((uint32_t)table->wide[k].code * 2654435761u) >> 16) & mask;
		while (grown[i].glyph) i = (i + 1) & mask;
		grown[i] = table->wide[k];
	}
	std::free(table->wide);
	table->wide = grown;
	table->wideCap = (uint16_t)newCap;
	return true;
}

// A new, empty record in the table's newest chunk (null if memory is out)
GlyphData* GuiTextRenderer::newGlyph(SizeTable* table) {
	if (!table->chunks || table->chunkUsed == GLYPHS_PER_CHUNK) {
		GlyphChunk* chunk = static_cast<GlyphChunk*>(std::malloc(sizeof(GlyphChunk)));
		if (!chunk) return nullptr;
		chunk->next = table->chunks;
		table->chunks = chunk;
		table->chunkUsed = 0;
	}
	return new (table->chunks->at(table->chunkUsed++)) GlyphData();
}

// Remembers a character's record. For a character above 255, reserveWide() must have succeeded.
void GuiTextRenderer::store(SizeTable* table, wchar_t charCode, GlyphData* glyph) {
	if ((uint32_t)charCode < 256) {
		table->fast[charCode] = glyph;
		return;
	}
	const uint32_t mask = table->wideCap - 1;
	uint32_t i = (((uint32_t)charCode * 2654435761u) >> 16) & mask;
	while (table->wide[i].glyph) i = (i + 1) & mask;
	table->wide[i].code = charCode;
	table->wide[i].glyph = glyph;
	table->wideCount++;
}

GlyphData* GuiTextRenderer::cacheGlyphData(wchar_t charCode) {
	SizeTable* table = current;

	// Metrics only: the glyph is loaded with the same flags it is rendered with, so the advance is the one drawing uses, but not rendered
	FT_UInt gIndex = FT_Get_Char_Index(ftFace, (FT_ULong)charCode);
	bool loaded = gIndex != 0 && (FT_Load_Glyph(ftFace, gIndex, GLYPH_LOAD_FLAGS | FT_LOAD_NO_BITMAP) == 0 ||
	                              FT_Load_Glyph(ftFace, gIndex, GLYPH_LOAD_FLAGS) == 0);
	if (loaded) {
		const FT_GlyphSlot slot = ftFace->glyph;
		// what rendering would turn into an 8-bit bitmap: an outline, or an embedded 8-bit bitmap
		if (slot->format == FT_GLYPH_FORMAT_OUTLINE || (slot->format == FT_GLYPH_FORMAT_BITMAP && slot->bitmap.pixel_mode == FT_PIXEL_MODE_GRAY)) {
			// Room for the entry is made before the record, so that nothing can fail once a record exists
			if ((uint32_t)charCode >= 256 && !reserveWide(table)) return nullptr; // out of memory: tried again next time
			GlyphData* charData = newGlyph(table);
			if (!charData) return nullptr;
			// Hinting rounds advance.x to whole pixels; the unrounded one keeps the spacing even
			const FT_Pos advanceX = slot->format == FT_GLYPH_FORMAT_OUTLINE ? (slot->linearHoriAdvance + 512) >> 10 : slot->advance.x;
			charData->glyphAdvanceX = (uint16_t)ToPenUnits(advanceX, scaleX);
			charData->glyphAdvanceY = (uint16_t)ToPenUnits(slot->advance.y, scaleY);
			charData->glyphIndex = (uint32_t)gIndex;

			store(table, charCode, charData);
			return charData;
		}
	}
	// Only the first 256 characters remember that the font lacks them (that costs nothing). Above that, asking
	// FreeType again is cheap, and a table of absent characters is memory for glyphs that will never be drawn.
	if ((uint32_t)charCode < 256) table->fast[charCode] = &missingGlyph;
	return nullptr;
}

// Rasterizes the glyph shifted right by phase / GLYPH_PHASES of a pixel
bool GuiTextRenderer::rasterize(uint32_t glyphIndex, int phase) {
	if (FT_Load_Glyph(ftFace, glyphIndex, GLYPH_LOAD_FLAGS | FT_LOAD_NO_BITMAP) != 0 &&
	    FT_Load_Glyph(ftFace, glyphIndex, GLYPH_LOAD_FLAGS) != 0)
		return false;

	FT_GlyphSlot slot = ftFace->glyph;
	if (phase && slot->format == FT_GLYPH_FORMAT_OUTLINE)
		FT_Outline_Translate(&slot->outline, phase * 64 / GLYPH_PHASES, 0);

	return FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL) == 0 && slot->format == FT_GLYPH_FORMAT_BITMAP &&
	       slot->bitmap.pixel_mode == FT_PIXEL_MODE_GRAY;
}

void GuiTextRenderer::renderGlyph(GlyphData* charData, int phase) {
	GlyphBitmap& out = charData->phase[phase];
	if (out.rendered) return;
	out.rendered = true; // whatever happens below, it is not tried again

	if (!rasterize(charData->glyphIndex, phase))
		return;

	FT_Bitmap* glyphBitmap = &ftFace->glyph->bitmap;

	// Design-pixel dims the quad is drawn at, so text lays out and
	// sizes identically to a scale of 1.0 while the texture is crisper.
	out.drawWidth = ToDesignF(glyphBitmap->width, scaleX);
	out.drawHeight = ToDesignF(glyphBitmap->rows, scaleY);
	out.left = (int16_t)ftFace->glyph->bitmap_left;
	out.drawOffsetY = ToDesignF(ftFace->glyph->bitmap_top, scaleY);

	// The vertical extents are the same in every phase
	charData->renderOffsetY = ToDesignPixels(ftFace->glyph->bitmap_top, scaleY);
	charData->renderOffsetMax = charData->renderOffsetY;
	charData->renderOffsetMin = ToDesignPixels((int)glyphBitmap->rows - ftFace->glyph->bitmap_top, scaleY);

	// Delegate Texture creation and data loading to the active backend
	out.texture = renderer->createTexture(glyphBitmap->width, glyphBitmap->rows);
	if (out.texture) {
		renderer->loadTextureData(out.texture, glyphBitmap);
	}
}

GlyphData* GuiTextRenderer::glyph(wchar_t charCode) {
	if (!current) {
		current = findSize(currentPixelSize);
		if (!current) return nullptr;
	}

	GlyphData* g = find(current, charCode);
	if (g) return g == &missingGlyph ? nullptr : g;
	return cacheGlyphData(charCode);
}

// --- Layout & Styling Engine ---

namespace {
	// Steps through the characters of a list of runs as if they were one string
	struct RunCursor {
		const GuiTextRun* runs;
		int count;
		int run = 0;
		uint32_t index = 0;

		RunCursor(const GuiTextRun* r, int n) : runs(r), count(r ? n : 0) {}

		bool next(wchar_t& ch) {
			while (run < count) {
				const GuiTextRun& r = runs[run];
				if (r.text && index < r.len && r.text[index]) {
					ch = r.text[index++];
					return true;
				}
				++run;
				index = 0;
			}
			return false;
		}
	};

	inline uint16_t ClampWidth(int w) {
		return w < 0 ? 0 : (w > 0xFFFF ? 0xFFFF : (uint16_t)w);
	}
}

int16_t GuiTextRenderer::getKerning(const GlyphData* prev, const GlyphData* glyph) {
	if (!ftKerningEnabled || !prev || !glyph) return 0;
	FT_Vector pairDelta;
	FT_Get_Kerning(ftFace, prev->glyphIndex, glyph->glyphIndex, FT_KERNING_UNFITTED, &pairDelta);
	return (int16_t)ToPenUnits(pairDelta.x, scaleX); // 1/64 design pixels
}

int16_t GuiTextRenderer::getStyleOffsetWidth(uint16_t width, uint32_t format) {
	if (format & GUI_TEXT_JUSTIFY_LEFT) return 0;
	else if (format & GUI_TEXT_JUSTIFY_CENTER) return -(width >> 1);
	else if (format & GUI_TEXT_JUSTIFY_RIGHT) return -width;
	return 0;
}

int16_t GuiTextRenderer::getStyleOffsetHeight(FontOffset* offset, uint32_t format) {
	switch (format & GUI_TEXT_ALIGN_MASK) {
		case GUI_TEXT_ALIGN_TOP: return offset->ascender;
		case GUI_TEXT_ALIGN_BOTTOM: return offset->descender;
		case GUI_TEXT_ALIGN_BASELINE: return 0;
		case GUI_TEXT_ALIGN_GLYPH_TOP: return offset->max;
		case GUI_TEXT_ALIGN_GLYPH_MIDDLE: return (offset->max + offset->min + 1) >> 1;
		case GUI_TEXT_ALIGN_GLYPH_BOTTOM: return offset->min;
		case GUI_TEXT_ALIGN_MIDDLE:
		default: return (offset->ascender + offset->descender + 1) >> 1;
	}
}

void GuiTextRenderer::getOffset(const GuiTextRun* runs, int runCount, FontOffset* offset) {
	int16_t strMax = 0, strMin = 9999;

	RunCursor cursor(runs, runCount);
	wchar_t ch;
	while (cursor.next(ch)) {
		GlyphData* glyphData = glyph(ch);
		if (glyphData) {
			renderGlyph(glyphData, 0);
			strMax = glyphData->renderOffsetMax > strMax ? glyphData->renderOffsetMax : strMax;
			strMin = glyphData->renderOffsetMin < strMin ? glyphData->renderOffsetMin : strMin;
		}
	}

	offset->ascender = ToDesignPixels(ftFace->size->metrics.ascender >> 6, scaleY);
	offset->descender = ToDesignPixels(ftFace->size->metrics.descender >> 6, scaleY);
	offset->max = strMax;
	offset->min = strMin;
}

// --- Metrics ---

uint16_t GuiTextRenderer::getWidth(const GuiTextRun* runs, int runCount) {
	int strWidth = 0;
	GlyphData* prev = nullptr;

	RunCursor cursor(runs, runCount);
	wchar_t ch;
	while (cursor.next(ch)) {
		GlyphData* glyphData = glyph(ch);
		if (glyphData) {
			strWidth += getKerning(prev, glyphData);
			strWidth += glyphData->glyphAdvanceX;
		}
		prev = glyphData;
	}
	return ClampWidth((strWidth + 32) >> 6); // pen units (1/64 px) to whole design pixels
}

int GuiTextRenderer::fitCount(const GuiTextRun* runs, int runCount, int maxWidth) {
	int strWidth = 0;
	GlyphData* prev = nullptr;
	int count = 0;
	int best = 0;

	RunCursor cursor(runs, runCount);
	wchar_t ch;
	while (cursor.next(ch)) {
		GlyphData* glyphData = glyph(ch);
		if (glyphData) {
			strWidth += getKerning(prev, glyphData);
			strWidth += glyphData->glyphAdvanceX;
		}
		prev = glyphData;
		++count;
		if (((strWidth + 32) >> 6) <= maxWidth) best = count;
	}
	return best;
}

uint16_t GuiTextRenderer::getLineHeight() {
	const int ascender = ToDesignPixels(ftFace->size->metrics.ascender >> 6, scaleY);
	const int descender = ToDesignPixels(ftFace->size->metrics.descender >> 6, scaleY);
	return ascender - descender; // the descender is negative
}

// --- Drawing Pipeline ---

void GuiTextRenderer::drawText(int16_t x, int16_t y, const GuiTextRun* runs, int runCount, PixelColor color, uint32_t renderFlags) {
	if (!runs || runCount <= 0) return;

	int32_t pen = 0; // pen position from x, in 1/64 design pixels
	int16_t x_offset = 0, y_offset = 0;
	FontOffset offset;

	// Layout Alignment Calculations. Left-justified text needs no width, and only the glyph-based
	// vertical alignments need the extents of the text itself (the others use the font's own metrics),
	// so the text is measured only when the answer is used.
	if ((renderFlags & GUI_TEXT_JUSTIFY_MASK) && !(renderFlags & GUI_TEXT_JUSTIFY_LEFT)) {
		x_offset = getStyleOffsetWidth(getWidth(runs, runCount), renderFlags);
	}
	if (renderFlags & GUI_TEXT_ALIGN_MASK) {
		const uint32_t vertical = renderFlags & GUI_TEXT_ALIGN_MASK;
		if (vertical == GUI_TEXT_ALIGN_GLYPH_TOP || vertical == GUI_TEXT_ALIGN_GLYPH_MIDDLE || vertical == GUI_TEXT_ALIGN_GLYPH_BOTTOM) {
			getOffset(runs, runCount, &offset);
		} else {
			offset.ascender = ToDesignPixels(ftFace->size->metrics.ascender >> 6, scaleY);
			offset.descender = ToDesignPixels(ftFace->size->metrics.descender >> 6, scaleY);
			offset.max = 0;
			offset.min = 0;
		}
		y_offset = getStyleOffsetHeight(&offset, renderFlags);
	}

	GlyphData* prev = nullptr;
	renderer->beginText();
	RunCursor cursor(runs, runCount);
	wchar_t ch;
	while (cursor.next(ch)) {
		GlyphData* glyphData = glyph(ch);

		if (glyphData) {
			pen += getKerning(prev, glyphData);

			// Where the glyph starts, in pixels of the target, to the nearest phase: the whole
			// pixels place the quad and the fraction picks the bitmap, which is then drawn 1:1
			const float originPx = ((float)(x + x_offset) + pen * (1.0f / 64.0f)) * scaleX;
			const int32_t steps = (int32_t)std::floor(originPx * GLYPH_PHASES + 0.5f);
			const int phase = ((steps % GLYPH_PHASES) + GLYPH_PHASES) % GLYPH_PHASES;

			renderGlyph(glyphData, phase); // measuring never rasterizes: the first draw does
			const GlyphBitmap& bitmap = glyphData->phase[phase];

			const float screenX = (float)((steps - phase) / GLYPH_PHASES + bitmap.left) / scaleX;
			const float screenY = std::floor(((float)(y + y_offset) - bitmap.drawOffsetY) * scaleY + 0.5f) / scaleY;
			renderer->drawQuadF(bitmap.texture, screenX, screenY, bitmap.drawWidth, bitmap.drawHeight, color);

			pen += glyphData->glyphAdvanceX;
		}
		prev = glyphData;
	}
	renderer->endText();

	// Process additional layout features (Underlines/Strikethrough)
	if (renderFlags & GUI_TEXT_STYLE_MASK) {
		getOffset(runs, runCount, &offset);
		drawTextFeature(x + x_offset, y + y_offset, getWidth(runs, runCount), &offset, renderFlags, color);
	}
}

void GuiTextRenderer::drawTextFeature(int16_t x, int16_t y, uint16_t width, FontOffset* offsetData, uint32_t format, const PixelColor& color) {
	uint16_t featureHeight = currentPixelSize >> 4 > 0 ? currentPixelSize >> 4 : 1;

	if (format & GUI_TEXT_STYLE_UNDERLINE) {
		renderer->drawFeature(x, y + 1, width, featureHeight, color);
	}
	if (format & GUI_TEXT_STYLE_STRIKE) {
		renderer->drawFeature(x, y - (offsetData->max >> 1), width, featureHeight, color);
	}
}

// --- UTF-8 ---

size_t GuiTextRenderer::utf8ToWide(const char* strChar, wchar_t* out, size_t outCap) {
	// how many characters may be written: all of them when only counting
	const size_t limit = out ? (outCap ? outCap - 1 : 0) : (size_t)-1;
	size_t count = 0;

	if (strChar) {
		const unsigned char* s = reinterpret_cast<const unsigned char*>(strChar);

		while (*s && count < limit) {
			uint32_t cp = *s;
			int extra = 0;
			uint32_t minCp = 0;
			uint32_t result = 0;
			size_t used = 1;

			if (cp < 0x80) {
				// ASCII
			}
			else if (cp >= 0xC2 && cp <= 0xDF) { extra = 1; cp &= 0x1F; minCp = 0x80; }
			else if (cp >= 0xE0 && cp <= 0xEF) { extra = 2; cp &= 0x0F; minCp = 0x800; }
			else if (cp >= 0xF0 && cp <= 0xF4) { extra = 3; cp &= 0x07; minCp = 0x10000; }
			// else: stray continuation byte / invalid lead - handled below as Latin-1

			result = cp;
			if (extra) {
				int n = 0;
				uint32_t v = cp;
				while (n < extra && (s[1 + n] & 0xC0) == 0x80) {
					v = (v << 6) | (s[1 + n] & 0x3F);
					++n;
				}

				bool valid = (n == extra) && v >= minCp && v <= 0x10FFFF && !(v >= 0xD800 && v <= 0xDFFF);
				if (valid && v > (uint32_t)WCHAR_MAX) valid = false; // can't represent in a 16-bit wchar_t
				if (valid) {
					result = v;
					used = 1 + extra;
				} else {
					result = *s; // invalid sequence: keep the lead byte as Latin-1
				}
			}

			if (out) out[count] = (wchar_t)result;
			++count;
			s += used;
		}
	}

	if (out && outCap) out[count] = L'\0';
	return count;
}

// FreeType's sfnt module uses brotli decoder (~175 KB). WOFF2 support is not needed - so we override it here
// The signature and the return value come from brotli/decode.h
// (BROTLI_DECODER_RESULT_ERROR is 0)
extern "C" int BrotliDecoderDecompress(size_t encodedSize, const uint8_t* encodedBuffer, size_t* decodedSize, uint8_t* decodedBuffer)
{
	(void)encodedSize;
	(void)encodedBuffer;
	(void)decodedSize;
	(void)decodedBuffer;
	return 0;
}
