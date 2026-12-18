#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace riff::pdf
{
/** What a PDF page draws, flattened into page coordinates: y grows downwards from the top edge, in points.
    Only what the tab importer needs: vector paths and text runs. Images, colours and clipping are ignored. */

struct Point
{
    double x = 0;
    double y = 0;
    bool operator== (const Point&) const = default;
};

/** One subpath. Curves are kept as their control points, flagged, so that glyph outlines stay comparable. */
struct Subpath
{
    std::vector<Point> points;
    /** Same size as points: true where the point is a Bezier control point. */
    std::vector<bool> control;
    bool closed = false;
};

enum class Paint : std::uint8_t { Stroke, Fill, FillStroke };

struct Shape
{
    std::vector<Subpath> subpaths;
    Paint paint = Paint::Stroke;
    /** Stroke width in page units (the current transform applied). */
    double lineWidth = 1;
    /** Number of Bezier segments, a quick test for glyph outlines. */
    int curves = 0;
};

/** One show-text operation. Positions are those of the first glyph's origin. */
struct TextRun
{
    std::string text;           // UTF-8 via ToUnicode where present, else the raw bytes as Latin-1
    double x = 0;
    double y = 0;
    double size = 0;            // font size times the vertical scale of the text matrix
    std::string font;           // BaseFont, or the resource name if there is none
};

struct Page
{
    double width = 0;
    double height = 0;
    std::vector<Shape> shapes;
    std::vector<TextRun> texts;
};

struct Document
{
    std::vector<Page> pages;
};

/** Reads classic PDF files (xref tables or a scan for objects, FlateDecode streams, form XObjects,
    Type0/TrueType/Type1/Type3 fonts with ToUnicode). Never throws; returns nullopt with a reason on failure. */
std::optional<Document> read (const std::string& bytes, std::string& error);
}
