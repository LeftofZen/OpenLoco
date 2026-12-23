#include "Graphics/TextRenderer.h"
#include "Graphics/DrawingContext.h"
#include "Graphics/Gfx.h"
#include "Graphics/ImageIds.h"
#include "Graphics/RenderTarget.h"
#include "Localisation/Formatting.h"
#include "Ui/WindowManager.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <string>

namespace OpenLoco::Gfx
{
    struct TextDrawingState
    {
        Font font;
        TextDrawFlags fontFlags;
        PaletteMap::Buffer<8> textColours{ 0 };
    };

    namespace Impl
    {
        enum class TextRenderMode : uint8_t
        {
            normal,
            yOffsets,
            ticker,
        };

        struct WrapResult
        {
            uint16_t maxWidth;
            uint16_t wrapCount;
            uint16_t numLinesToDisplayAllChars;
        };

        static uint16_t getLineHeight(Font font)
        {
            if (font == Font::medium_normal || font == Font::medium_bold)
            {
                return 10;
            }
            else if (font == Font::small)
            {
                return 6;
            }
            else if (font == Font::large)
            {
                return 18;
            }
            return 0;
        }

        static uint16_t getSmallerLineHeight(Font font)
        {
            if (font == Font::medium_normal || font == Font::medium_bold)
            {
                return 5;
            }
            else if (font == Font::small)
            {
                return 3;
            }
            else if (font == Font::large)
            {
                return 9;
            }
            return 0;
        }

        static void setTextColours(TextDrawingState& drawState, PaletteIndex_t pal1, PaletteIndex_t pal2, PaletteIndex_t pal3)
        {
            if ((drawState.fontFlags & TextDrawFlags::inset) != TextDrawFlags::none)
            {
                return;
            }

            drawState.textColours[PaletteIndex::textRemap0] = pal1;
            drawState.textColours[PaletteIndex::textRemap1] = PaletteIndex::transparent;
            drawState.textColours[PaletteIndex::textRemap2] = PaletteIndex::transparent;
            if ((drawState.fontFlags & TextDrawFlags::outline) != TextDrawFlags::none)
            {
                drawState.textColours[PaletteIndex::textRemap1] = pal2;
                drawState.textColours[PaletteIndex::textRemap2] = pal3;
            }
        }

        static void setTextColour(TextDrawingState& drawState, int colour)
        {
            const auto* el = getG1Element(ImageIds::text_palette);
            setTextColours(drawState, el->offset[colour * 4 + 0], el->offset[colour * 4 + 1], el->offset[colour * 4 + 2]);
        }

        static Ui::Point renderText(
            TextDrawingState& drawState,
            DrawingContext& ctx,
            const RenderTarget& rt,
            Ui::Point origin,
            const char* str,
            TextRenderMode mode,
            const int8_t* yOffsets,
            int16_t* numChars)
        {
            Ui::Point pos = origin;
            while (true)
            {
                if (mode == TextRenderMode::ticker && numChars != nullptr && *numChars == 0)
                {
                    break;
                }

                // When off-screen in y dimension don't draw text
                // In original this check only performed if pos.y updated instead of every loop
                bool offscreen = true;
                if (mode == TextRenderMode::yOffsets)
                {
                    // Note: 39 unlike drawString
                    if (pos.y + 39 > rt.y)
                    {
                        if (rt.y + rt.height > pos.y - 20)
                        {
                            offscreen = false;
                        }
                    }
                }
                else
                {
                    if (pos.y + 19 > rt.y)
                    {
                        if (rt.y + rt.height > pos.y)
                        {
                            offscreen = false;
                        }
                    }
                }

                const auto chr = static_cast<uint8_t>(*str);
                str++;

                switch (chr)
                {
                    case 0U:
                        return pos;

                    case ControlCodes::adjustPalette:
                        // This control character does not appear in the localisation files
                        assert(false);
                        str++;
                        break;

                    case ControlCodes::newlineSmaller:
                        pos.x = origin.x;
                        pos.y += getSmallerLineHeight(drawState.font);
                        break;

                    case ControlCodes::newline:
                        pos.x = origin.x;
                        pos.y += getLineHeight(drawState.font);
                        break;

                    case ControlCodes::moveX:
                    {
                        uint8_t offset = *str;
                        str++;
                        pos.x = origin.x + offset;

                        break;
                    }

                    case ControlCodes::newlineXY:
                    {
                        uint8_t offset = *str;
                        str++;
                        pos.x = origin.x + offset;

                        offset = *str;
                        str++;
                        pos.y = origin.y + offset;

                        break;
                    }

                    case ControlCodes::Font::small:
                        drawState.font = Font::small;
                        break;
                    case ControlCodes::Font::large:
                        drawState.font = Font::large;
                        break;
                    case ControlCodes::Font::regular:
                        drawState.font = Font::medium_normal;
                        break;
                    case ControlCodes::Font::bold:
                        drawState.font = Font::medium_bold;
                        break;
                    case ControlCodes::Font::outline:
                        drawState.fontFlags |= TextDrawFlags::outline;
                        break;
                    case ControlCodes::Font::outlineOff:
                        drawState.fontFlags &= ~TextDrawFlags::outline;
                        break;
                    case ControlCodes::windowColour1:
                    {
                        auto hue = Ui::WindowManager::getWindowColour(Ui::WindowColour::primary).c();
                        setTextColours(drawState, Colours::getShade(hue, 7), PaletteIndex::black0, PaletteIndex::black0);
                        break;
                    }
                    case ControlCodes::windowColour2:
                    {
                        auto hue = Ui::WindowManager::getWindowColour(Ui::WindowColour::secondary).c();
                        setTextColours(drawState, Colours::getShade(hue, 9), PaletteIndex::black0, PaletteIndex::black0);
                        break;
                    }
                    case ControlCodes::windowColour3:
                    {
                        auto hue = Ui::WindowManager::getWindowColour(Ui::WindowColour::tertiary).c();
                        setTextColours(drawState, Colours::getShade(hue, 9), PaletteIndex::black0, PaletteIndex::black0);
                        break;
                    }
                    case ControlCodes::windowColour4:
                    {
                        auto hue = Ui::WindowManager::getWindowColour(Ui::WindowColour::quaternary).c();
                        setTextColours(drawState, Colours::getShade(hue, 9), PaletteIndex::black0, PaletteIndex::black0);
                        break;
                    }

                    case ControlCodes::inlineSpriteStr:
                    {
                        uint32_t image = ((uint32_t*)str)[0];
                        ImageId imageId{ image & 0x7FFFF };
                        str += 4;

                        if (mode == TextRenderMode::yOffsets)
                        {
                            // Not handled for YOffsets code
                            assert(false);
                        }
                        else if (mode == TextRenderMode::ticker)
                        {
                            ctx.drawImage(ZoomLevel::full, pos.x, pos.y, image);

                            // For some reason the wrapStringTicker doesn't do this??
                            if (numChars != nullptr)
                            {
                                (*numChars)--;
                            }
                            pos.x += getG1Element(imageId.getIndex())->width;
                        }
                        else
                        {
                            if ((drawState.fontFlags & TextDrawFlags::inset) != TextDrawFlags::none)
                            {
                                ctx.drawImageSolid(pos, imageId, drawState.textColours[PaletteIndex::textRemap2]);
                                ctx.drawImageSolid(pos + Ui::Point{ 1, 1 }, imageId, drawState.textColours[PaletteIndex::textRemap0]);
                            }
                            else
                            {
                                ctx.drawImage(ZoomLevel::full, pos.x, pos.y, image);
                            }

                            pos.x += getG1Element(imageId.getIndex())->width;
                        }
                        break;
                    }

                    case ControlCodes::Colour::black:
                        setTextColour(drawState, 0);
                        break;

                    case ControlCodes::Colour::grey:
                        setTextColour(drawState, 1);
                        break;

                    case ControlCodes::Colour::white:
                        setTextColour(drawState, 2);
                        break;

                    case ControlCodes::Colour::red:
                        setTextColour(drawState, 3);
                        break;

                    case ControlCodes::Colour::green:
                        setTextColour(drawState, 4);
                        break;

                    case ControlCodes::Colour::yellow:
                        setTextColour(drawState, 5);
                        break;

                    case ControlCodes::Colour::topaz:
                        setTextColour(drawState, 6);
                        break;

                    case ControlCodes::Colour::celadon:
                        setTextColour(drawState, 7);
                        break;

                    case ControlCodes::Colour::babyBlue:
                        setTextColour(drawState, 8);
                        break;

                    case ControlCodes::Colour::paleLavender:
                        setTextColour(drawState, 9);
                        break;

                    case ControlCodes::Colour::paleGold:
                        setTextColour(drawState, 10);
                        break;

                    case ControlCodes::Colour::lightPink:
                        setTextColour(drawState, 11);
                        break;

                    case ControlCodes::Colour::pearlAqua:
                        setTextColour(drawState, 12);
                        break;

                    case ControlCodes::Colour::paleSilver:
                        setTextColour(drawState, 13);
                        break;

                    default:
                        if (mode == TextRenderMode::yOffsets)
                        {
                            if (pos.x >= rt.x + rt.width)
                            {
                                offscreen = true;
                            }
                            if (!offscreen)
                            {
                                if (pos.x + 26 < rt.x)
                                {
                                    pos.x += Gfx::getCharacterWidth(drawState.font, chr);
                                    yOffsets++;
                                }
                                else
                                {
                                    if (chr >= 32)
                                    {
                                        // Use withPrimary to set imageId flag to use the correct palette code (Colour::black is not actually used)
                                        const auto chrImage = getImageForCharacter(drawState.font, chr);
                                        ctx.drawImagePaletteSet(pos + Ui::Point(0, *yOffsets), chrImage.withPrimary(Colour::black), PaletteMap::View{ drawState.textColours }, {});
                                        pos.x += Gfx::getCharacterWidth(drawState.font, chr);
                                        yOffsets++;
                                    }
                                    else
                                    {
                                        // Unhandled control code
                                        assert(false);
                                    }
                                }
                            }
                        }
                        else if (mode == TextRenderMode::ticker)
                        {
                            if (chr >= 32)
                            {
                                if (numChars != nullptr)
                                {
                                    (*numChars)--;
                                }
                            }
                            if (!offscreen)
                            {
                                // When off-screen in the y dimension there is no requirement to keep pos.x correct
                                if (chr >= 32)
                                {
                                    // Use withPrimary to set imageId flag to use the correct palette code (Colour::black is not actually used)
                                    const auto chrImage = getImageForCharacter(drawState.font, chr);
                                    ctx.drawImagePaletteSet(pos, chrImage.withPrimary(Colour::black), PaletteMap::View{ drawState.textColours }, {});
                                    pos.x += Gfx::getCharacterWidth(drawState.font, chr);
                                }
                                else
                                {
                                    // Unhandled control code
                                    assert(false);
                                }
                            }
                        }
                        else
                        {
                            if (!offscreen)
                            {
                                // When off-screen in the y dimension there is no requirement to keep pos.x correct
                                if (chr >= 32)
                                {
                                    const auto chrImage = getImageForCharacter(drawState.font, chr);
                                    // Use withPrimary to set imageId flag to use the correct palette code (Colour::black is not actually used)
                                    ctx.drawImagePaletteSet(pos, chrImage.withPrimary(Colour::black), PaletteMap::View{ drawState.textColours }, {});
                                    pos.x += Gfx::getCharacterWidth(drawState.font, chr);
                                }
                                else
                                {
                                    // Unhandled control code
                                    assert(false);
                                }
                            }
                        }
                        break;
                }
            }

            return pos;
        }

        /**
         * 0x00451025
         *
         * @param x  @<cx>
         * @param y @<dx>
         * @param colour @<al>
         * @param rt @<edi>
         * @param text @<esi>
         */
        static Ui::Point drawStringCore(TextDrawingState& drawState, DrawingContext& ctx, const RenderTarget& rt, Ui::Point origin, AdvancedColour colour, const char* str)
        {
            if (colour.isFE())
            {
                return renderText(drawState, ctx, rt, origin, str, TextRenderMode::normal, nullptr, nullptr);
            }

            if (colour.isFD())
            {
                drawState.fontFlags = TextDrawFlags::none;
                setTextColour(drawState, 0);
                return renderText(drawState, ctx, rt, origin, str, TextRenderMode::normal, nullptr, nullptr);
            }

            if (origin.x >= rt.x + rt.width)
            {
                return origin;
            }

            if (origin.x < rt.x - 1280)
            {
                return origin;
            }

            if (origin.y >= rt.y + rt.height)
            {
                return origin;
            }

            if (origin.y < rt.y - 90)
            {
                return origin;
            }

            if (colour.isFF())
            {
                return renderText(drawState, ctx, rt, origin, str, TextRenderMode::normal, nullptr, nullptr);
            }

            drawState.fontFlags = TextDrawFlags::none;
            if (drawState.font == Font::m1)
            {
                drawState.font = Font::medium_bold;
                drawState.fontFlags |= TextDrawFlags::dark;
            }
            else if (drawState.font == Font::m2)
            {
                drawState.font = Font::medium_bold;
                drawState.fontFlags |= TextDrawFlags::dark;
                drawState.fontFlags |= TextDrawFlags::extraDark;
            }

            drawState.textColours[PaletteIndex::transparent] = PaletteIndex::transparent;
            drawState.textColours[PaletteIndex::textRemap0] = Colours::getShade(Colour::mutedDarkPurple, 5);
            drawState.textColours[PaletteIndex::textRemap1] = Colours::getShade(Colour::mutedRed, 5);
            drawState.textColours[PaletteIndex::textRemap2] = Colours::getShade(Colour::blue, 5);

            if (colour.isOutline())
            {
                colour = colour.clearOutline();
                drawState.fontFlags |= TextDrawFlags::outline;
            }

            if (colour.isInset())
            {
                colour = colour.clearInset();
                drawState.fontFlags |= TextDrawFlags::inset;
            }

            if ((drawState.fontFlags & TextDrawFlags::inset) != TextDrawFlags::none)
            {
                if ((drawState.fontFlags & TextDrawFlags::dark) != TextDrawFlags::none && (drawState.fontFlags & TextDrawFlags::extraDark) != TextDrawFlags::none)
                {
                    drawState.textColours[PaletteIndex::textRemap0] = Colours::getShade(colour.c(), 2);
                    drawState.textColours[PaletteIndex::textRemap1] = PaletteIndex::transparent;
                    drawState.textColours[PaletteIndex::textRemap2] = Colours::getShade(colour.c(), 4);
                }
                else if ((drawState.fontFlags & TextDrawFlags::dark) != TextDrawFlags::none)
                {
                    drawState.textColours[PaletteIndex::textRemap0] = Colours::getShade(colour.c(), 3);
                    drawState.textColours[PaletteIndex::textRemap1] = PaletteIndex::transparent;
                    drawState.textColours[PaletteIndex::textRemap2] = Colours::getShade(colour.c(), 5);
                }
                else
                {
                    drawState.textColours[PaletteIndex::textRemap0] = Colours::getShade(colour.c(), 4);
                    drawState.textColours[PaletteIndex::textRemap1] = PaletteIndex::transparent;
                    drawState.textColours[PaletteIndex::textRemap2] = Colours::getShade(colour.c(), 6);
                }
            }
            else
            {
                setTextColours(drawState, Colours::getShade(colour.c(), 9), PaletteIndex::black0, PaletteIndex::black0);
            }

            return renderText(drawState, ctx, rt, origin, str, TextRenderMode::normal, nullptr, nullptr);
        }

        // Use only with buffer mangled by wrapString
        static const char* advanceToNextLineWrapped(const char* str)
        {
            // Traverse the buffer for the next line
            const char* ptr = str;
            while (true)
            {
                const auto chr = static_cast<uint8_t>(*ptr++);
                if (chr == 0U)
                {
                    return ptr;
                }

                if (chr >= ControlCodes::oneArgBegin && chr < ControlCodes::oneArgEnd)
                {
                    // Skip argument
                    ptr++;
                }
                else if (chr >= ControlCodes::twoArgBegin && chr < ControlCodes::twoArgEnd)
                {
                    // Skip argument
                    ptr += 2;
                }
                else if (chr >= ControlCodes::fourArgBegin && chr < ControlCodes::fourArgEnd)
                {
                    // Skip argument
                    ptr += 4;
                }
            }

            return nullptr;
        }

        // 0x00495301
        static WrapResult wrapStringImpl(Font font, char* buffer, uint16_t stringWidth, bool tickerMode, uint16_t numCharacters)
        {
            uint16_t wrapCount = 0;
            uint16_t maxWidth = 0;
            uint16_t numLinesToDisplayAllChars = 1;
            int16_t charNum = tickerMode ? static_cast<int16_t>(numCharacters) : 0;

            for (auto* ptr = buffer; *ptr != '\0';)
            {
                auto* startLine = ptr;
                uint16_t lineWidth = 0;
                auto lastWordLineWith = lineWidth;
                auto lastWordCharNum = charNum;
                auto* wordStart = ptr;
                for (; *ptr != '\0' && lineWidth < stringWidth; ++ptr)
                {
                    const auto chr = static_cast<uint8_t>(*ptr);
                    if (chr >= ControlCodes::noArgBegin && chr < ControlCodes::noArgEnd)
                    {
                        bool forceEndl = false;
                        switch (chr)
                        {
                            case ControlCodes::newline:
                            {
                                *ptr = '\0';
                                forceEndl = true;
                                ++ptr; // Skip over '\0' when forcing a new line
                                wrapCount++;
                                maxWidth = std::max(maxWidth, lineWidth);
                                if (tickerMode && charNum > 0)
                                {
                                    numLinesToDisplayAllChars++;
                                }
                                break;
                            }
                            case ControlCodes::Font::small:
                                font = Font::small;
                                break;
                            case ControlCodes::Font::large:
                                font = Font::large;
                                break;
                            case ControlCodes::Font::bold:
                                font = Font::medium_bold;
                                break;
                            case ControlCodes::Font::regular:
                                font = Font::medium_normal;
                                break;
                        }
                        if (forceEndl)
                        {
                            break;
                        }
                    }
                    else if (chr >= ControlCodes::oneArgBegin && chr < ControlCodes::oneArgEnd)
                    {
                        switch (chr)
                        {
                            case ControlCodes::moveX:
                                lineWidth = static_cast<uint8_t>(ptr[1]);
                                break;
                        }
                        ptr += 1;
                    }
                    else if (chr >= ControlCodes::twoArgBegin && chr < ControlCodes::twoArgEnd)
                    {
                        ptr += 2;
                    }
                    else if (chr >= ControlCodes::fourArgBegin && chr < ControlCodes::fourArgEnd)
                    {
                        switch (chr)
                        {
                            case ControlCodes::inlineSpriteStr:
                            {
                                uint32_t image = *reinterpret_cast<const uint32_t*>(ptr);
                                ImageId imageId{ image & 0x7FFFF };
                                auto* el = getG1Element(imageId.getIndex());
                                if (el != nullptr)
                                {
                                    lineWidth += el->width;
                                }
                                break;
                            }
                        }
                        ptr += 4;
                    }
                    else
                    {
                        if (*ptr == ' ')
                        {
                            wordStart = ptr;
                            lastWordLineWith = lineWidth;
                            lastWordCharNum = charNum;
                        }
                        if (tickerMode)
                        {
                            charNum--;
                        }
                        lineWidth += Gfx::getCharacterWidth(font, static_cast<uint8_t>(*ptr));
                    }
                }
                if (lineWidth >= stringWidth || *ptr == '\0')
                {
                    if (startLine == wordStart || (*ptr == '\0' && lineWidth < stringWidth))
                    {
                        maxWidth = std::max(maxWidth, lineWidth);
                        if (startLine == wordStart && *ptr != '\0')
                        {
                            // Shuffle the string forward by one to make space for line ending
                            const auto len = StringManager::locoStrlen(ptr) + 1; // +1 for null termination
                            std::copy_backward(ptr, ptr + len, ptr + len + 1);
                            // Insert line ending
                            *ptr++ = '\0';
                        }
                    }
                    else
                    {
                        maxWidth = std::max(maxWidth, lastWordLineWith);
                        if (tickerMode)
                        {
                            charNum = lastWordCharNum;
                            if (charNum > 0)
                            {
                                numLinesToDisplayAllChars++;
                            }
                        }
                        // Insert line ending instead of space character
                        *wordStart = '\0';
                        ptr = wordStart + 1;
                    }
                    wrapCount++;
                }
            }

            return { maxWidth, wrapCount, numLinesToDisplayAllChars };
        }

        /**
         * 0x00495685
         *
         * @param buffer @<esi>
         * @return width @<cx>
         */
        static uint16_t measureStringImpl(Font font, const char* str, TextMeasureMode mode)
        {
            uint16_t width = 0;
            uint16_t maxWidth = 0;

            while (*str != '\0')
            {
                const auto chr = static_cast<uint8_t>(*str);
                str++;

                if (chr >= 32)
                {
                    width += Gfx::getCharacterWidth(font, chr);
                    continue;
                }

                switch (chr)
                {
                    case ControlCodes::moveX:
                        if (mode == TextMeasureMode::maxWidth)
                        {
                            maxWidth = std::max(width, maxWidth);
                        }
                        width = *str;
                        str++;
                        break;

                    case ControlCodes::adjustPalette:
                    case 3:
                    case 4:
                        str++;
                        break;

                    case ControlCodes::newline:
                        if (mode == TextMeasureMode::newLinedWidth)
                        {
                            maxWidth = std::max(width, maxWidth);
                            width = 0;
                        }
                        break;

                    case ControlCodes::newlineSmaller:
                        break;

                    case ControlCodes::Font::small:
                        font = Font::small;
                        break;

                    case ControlCodes::Font::large:
                        font = Font::large;
                        break;

                    case ControlCodes::Font::bold:
                        font = Font::medium_bold;
                        break;

                    case ControlCodes::Font::regular:
                        font = Font::medium_normal;
                        break;

                    case ControlCodes::Font::outline:
                    case ControlCodes::Font::outlineOff:
                    case ControlCodes::windowColour1:
                    case ControlCodes::windowColour2:
                    case ControlCodes::windowColour3:
                    case ControlCodes::windowColour4:
                        break;

                    case ControlCodes::newlineXY:
                        if (mode == TextMeasureMode::newLinedWidth)
                        {
                            str += 2;
                        }
                        else
                        {
                            if (mode == TextMeasureMode::maxWidth)
                            {
                                maxWidth = std::max(width, maxWidth);
                            }
                            width = *str++;
                            str++;
                        }
                        break;

                    case ControlCodes::inlineSpriteStr:
                    {
                        const uint32_t image = reinterpret_cast<const uint32_t*>(str)[0];
                        const uint32_t imageId = image & 0x7FFFF;
                        str += 4;
                        width += getG1Element(imageId)->width;
                        break;
                    }

                    default:
                        if (chr <= 0x16)
                        {
                            str += 2;
                        }
                        else
                        {
                            str += 4;
                        }
                        break;
                }
            }

            if (mode == TextMeasureMode::maxWidth || mode == TextMeasureMode::newLinedWidth)
            {
                maxWidth = std::max(width, maxWidth);
                return maxWidth;
            }
            return width;
        }

        static int16_t clipStringImpl(Font font, int16_t width, char* string);

        static TextMetrics measureStringImpl(Font font, const char* str, char* mutableStr, const TextMeasureOptions& options)
        {
            TextMetrics metrics;
            switch (options.mode)
            {
                case TextMeasureMode::width:
                    metrics.width = measureStringImpl(font, str, TextMeasureMode::width);
                    metrics.maxWidth = metrics.width;
                    metrics.lineCount = 1;
                    break;
                case TextMeasureMode::maxWidth:
                    metrics.maxWidth = measureStringImpl(font, str, TextMeasureMode::maxWidth);
                    metrics.width = metrics.maxWidth;
                    metrics.lineCount = 1;
                    break;
                case TextMeasureMode::newLinedWidth:
                    metrics.maxWidth = measureStringImpl(font, str, TextMeasureMode::newLinedWidth);
                    metrics.width = metrics.maxWidth;
                    metrics.lineCount = 1;
                    break;
                case TextMeasureMode::wrap:
                {
                    auto result = wrapStringImpl(font, mutableStr, static_cast<uint16_t>(options.width), false, 0);
                    metrics.maxWidth = result.maxWidth;
                    metrics.width = result.maxWidth;
                    metrics.lineCount = std::max<uint16_t>(result.wrapCount, 1);
                    break;
                }
                case TextMeasureMode::clip:
                {
                    metrics.width = clipStringImpl(font, static_cast<int16_t>(options.width), mutableStr);
                    metrics.maxWidth = metrics.width;
                    metrics.lineCount = 1;
                    break;
                }
            }
            return metrics;
        }

        // 0x004957C4
        static int16_t clipStringImpl(Font font, int16_t width, char* string)
        {
            if (width < 6)
            {
                *string = '\0';
                return 0;
            }

            // If width of the full string is less than allowed width then we don't need to clip
            auto clippedWidth = measureStringImpl(font, string, TextMeasureMode::width);
            if (clippedWidth <= width)
            {
                return clippedWidth;
            }

            // Append each character 1 by 1 with an ellipsis on the end until width is exceeded
            std::string bestString;
            std::string curString;

            for (const auto* chr = string; *chr != '\0'; ++chr)
            {
                curString.push_back(*chr);
                switch (static_cast<uint8_t>(*chr))
                {
                    case ControlCodes::moveX:
                        curString.push_back(*++chr);
                        break;

                    case ControlCodes::adjustPalette:
                    case 3:
                    case 4:
                        curString.push_back(*++chr);
                        break;

                    case ControlCodes::newline:
                    case ControlCodes::newlineSmaller:
                    case ControlCodes::Font::small:
                    case ControlCodes::Font::large:
                    case ControlCodes::Font::bold:
                    case ControlCodes::Font::regular:
                    case ControlCodes::Font::outline:
                    case ControlCodes::Font::outlineOff:
                    case ControlCodes::windowColour1:
                    case ControlCodes::windowColour2:
                    case ControlCodes::windowColour3:
                    case ControlCodes::windowColour4:
                        break;

                    case ControlCodes::inlineSpriteStr:
                        curString.push_back(*++chr);
                        curString.push_back(*++chr);
                        curString.push_back(*++chr);
                        curString.push_back(*++chr);
                        break;

                    case ControlCodes::newlineXY:
                        curString.push_back(*++chr);
                        curString.push_back(*++chr);
                        break;

                    default:
                        if (static_cast<uint8_t>(*chr) <= 0x16)
                        {
                            curString.push_back(*++chr);
                            curString.push_back(*++chr);
                        }
                        else if (static_cast<uint8_t>(*chr) < 32)
                        {
                            curString.push_back(*++chr);
                            curString.push_back(*++chr);
                            curString.push_back(*++chr);
                            curString.push_back(*++chr);
                        }
                        break;
                }

                auto ellipseString = curString;
                ellipseString.append("...");

                auto ellipsedWidth = measureStringImpl(font, ellipseString.c_str(), TextMeasureMode::width);
                if (ellipsedWidth < width)
                {
                    // Keep best string with ellipse
                    bestString = ellipseString;
                }
                else
                {
                    StringManager::locoStrcpy(string, bestString.c_str());
                    return measureStringImpl(font, string, TextMeasureMode::width);
                }
            }
            return measureStringImpl(font, string, TextMeasureMode::width);
        }

        static Ui::Point drawStringImpl(
            TextDrawingState& drawState,
            DrawingContext& ctx,
            const RenderTarget& rt,
            Ui::Point origin,
            AdvancedColour colour,
            const char* text,
            char* mutableText,
            const TextDrawOptions& options)
        {
            if (options.ticker)
            {
                // Setup the text colours (FIXME: This should be a separate function)
                const auto curDrawState = drawState;
                char empty[1] = "";
                drawStringCore(drawState, ctx, rt, origin, colour, empty);
                drawState = curDrawState;

                char* buffer = mutableText;
                const auto wrapResult = wrapStringImpl(drawState.font, buffer, static_cast<uint16_t>(options.width), true, static_cast<uint16_t>(options.tickerCharacters));
                const auto numLinesToDisplayAllChars = wrapResult.numLinesToDisplayAllChars;
                const auto lineToDisplayFrom = numLinesToDisplayAllChars - static_cast<uint16_t>(options.tickerLines);

                // wrapString might change the font due to formatting codes
                uint16_t lineHeight = getLineHeight(drawState.font); // _112D404

                Ui::Point point = origin;
                if (lineToDisplayFrom > 0)
                {
                    point.y -= lineHeight * lineToDisplayFrom;
                }
                const char* ptr = buffer;

                int16_t numChars = static_cast<int16_t>(options.tickerCharacters);
                for (auto i = 0; ptr != nullptr && i < numLinesToDisplayAllChars; i++)
                {
                    uint16_t lineWidth = measureStringImpl(drawState.font, ptr, TextMeasureMode::width);

                    renderText(drawState, ctx, rt, point - Ui::Point(lineWidth / 2, 0), ptr, TextRenderMode::ticker, nullptr, &numChars);
                    ptr = advanceToNextLineWrapped(ptr);
                    point.y += lineHeight;
                }
                return point;
            }

            if (options.yOffsets != nullptr)
            {
                // This function has been somewhat simplified removing unreachable parts
                if (colour.isFE())
                {
                    assert(false);
                    return origin;
                }
                if (origin.x >= rt.x + rt.width)
                {
                    return origin;
                }

                if (origin.x < rt.x - 1280)
                {
                    return origin;
                }

                if (origin.y >= rt.y + rt.height)
                {
                    return origin;
                }

                // Note: 60 not 90 like drawString
                if (origin.y < rt.y - 60)
                {
                    return origin;
                }

                drawState.fontFlags = TextDrawFlags::none;

                setTextColours(drawState, Colours::getShade(colour.c(), 9), PaletteIndex::black0, PaletteIndex::black0);

                renderText(drawState, ctx, rt, origin, text, TextRenderMode::yOffsets, options.yOffsets, nullptr);
                return origin;
            }

            if (options.preWrapped)
            {
                // Setup the text colours (FIXME: This should be a separate function)
                char empty[1] = "";
                drawStringCore(drawState, ctx, rt, origin, colour, empty);

                const char* ptr = text;
                auto basePoint = origin;

                for (int32_t i = 0; i < options.lineCount && ptr != nullptr; ++i)
                {
                    uint16_t lineWidth = measureStringImpl(drawState.font, ptr, TextMeasureMode::width);

                    auto point = basePoint;
                    point.x -= lineWidth / 2;

                    drawStringCore(drawState, ctx, rt, point, AdvancedColour::FE(), ptr);

                    ptr = advanceToNextLineWrapped(ptr);
                    basePoint.y += getLineHeight(drawState.font);
                }

                return basePoint;
            }

            if (options.wrap == TextWrapMode::wrap)
            {
                // Setup the text colours (FIXME: This should be a separate function)
                const auto curDrawState = drawState;
                char empty[1] = "";
                drawStringCore(drawState, ctx, rt, origin, colour, empty);
                drawState = curDrawState;

                char* buffer = mutableText;
                const auto wrapResult = wrapStringImpl(drawState.font, buffer, static_cast<uint16_t>(options.width), false, 0);
                const auto lineCount = std::max<uint16_t>(wrapResult.wrapCount, 1);

                // wrapString might change the font due to formatting codes
                uint16_t lineHeight = getLineHeight(drawState.font); // _112D404

                if (options.align == TextAlign::centre)
                {
                    Ui::Point basePoint = origin;
                    basePoint.y -= (lineHeight / 2) * (lineCount - 1);

                    const char* ptr = buffer;
                    uint16_t lineWidth{};
                    uint16_t maxLineWidth{};

                    for (auto i = 0; ptr != nullptr && i < lineCount; i++)
                    {
                        lineWidth = measureStringImpl(drawState.font, ptr, TextMeasureMode::width);
                        maxLineWidth = std::max(lineWidth, maxLineWidth);

                        auto point = basePoint;
                        point.x -= lineWidth / 2;

                        drawStringCore(drawState, ctx, rt, point, AdvancedColour::FE(), ptr);
                        ptr = advanceToNextLineWrapped(ptr);

                        basePoint.y += lineHeight;
                    }

                    basePoint.x -= maxLineWidth / 2;

                    return basePoint;
                }
                else
                {
                    auto point = origin;

                    const char* ptr = buffer;
                    for (auto i = 0; ptr != nullptr && i < lineCount; i++)
                    {
                        drawStringCore(drawState, ctx, rt, point, AdvancedColour::FE(), ptr);
                        ptr = advanceToNextLineWrapped(ptr);
                        point.y += lineHeight;
                    }

                    return point;
                }
            }

            const char* str = text;
            uint16_t width = 0;
            bool widthComputed = false;

            if (options.wrap == TextWrapMode::clip)
            {
                char* buffer = mutableText;
                width = clipStringImpl(drawState.font, static_cast<int16_t>(options.width), buffer);
                str = buffer;
                widthComputed = true;
            }

            if (options.align == TextAlign::centre || options.align == TextAlign::right || options.underline)
            {
                if (!widthComputed)
                {
                    width = measureStringImpl(drawState.font, str, TextMeasureMode::width);
                    widthComputed = true;
                }
            }

            Ui::Point point = origin;
            if (options.align == TextAlign::centre)
            {
                point.x = origin.x - (width / 2);

                if (options.wrap == TextWrapMode::none && point.x < 0)
                {
                    return origin;
                }
            }
            else if (options.align == TextAlign::right)
            {
                point.x -= width;
            }

            auto result = drawStringCore(drawState, ctx, rt, point, colour, str);

            if (options.underline)
            {
                // Draw underline
                ctx.drawRect(point.x, point.y + 11, width, 1, drawState.textColours[PaletteIndex::textRemap0], RectFlags::none);
                if (drawState.textColours[PaletteIndex::textRemap1] != 0)
                {
                    ctx.drawRect(point.x, point.y + 12, width, 1, drawState.textColours[PaletteIndex::textRemap1], RectFlags::none);
                }

                if (options.align == TextAlign::right)
                {
                    return point;
                }
            }

            return result;
        }
    } // namespace Impl

    TextRenderer::TextRenderer(DrawingContext& ctx)
        : _ctx(ctx)
    {
    }

    Font TextRenderer::getCurrentFont() const
    {
        return _currentFontSpriteBase;
    }

    void TextRenderer::setCurrentFont(Font base)
    {
        _currentFontSpriteBase = base;
    }

    Ui::Point TextRenderer::drawString(Ui::Point origin, AdvancedColour colour, const char* str, const TextDrawOptions& options)
    {
        auto& rt = _ctx.currentRenderTarget();

        TextDrawingState drawState;
        drawState.font = _currentFontSpriteBase;
        drawState.fontFlags = _currentFontFlags;

        return Impl::drawStringImpl(drawState, _ctx, rt, origin, colour, str, const_cast<char*>(str), options);
    }

    Ui::Point TextRenderer::drawString(Ui::Point origin, AdvancedColour colour, char* str, const TextDrawOptions& options)
    {
        auto& rt = _ctx.currentRenderTarget();

        TextDrawingState drawState;
        drawState.font = _currentFontSpriteBase;
        drawState.fontFlags = _currentFontFlags;

        return Impl::drawStringImpl(drawState, _ctx, rt, origin, colour, str, str, options);
    }

    Ui::Point TextRenderer::drawString(Ui::Point origin, AdvancedColour colour, StringId stringId, FormatArgumentsView args, const TextDrawOptions& options)
    {
        char buffer[512];
        StringManager::formatString(buffer, std::size(buffer), stringId, args);

        auto& rt = _ctx.currentRenderTarget();

        TextDrawingState drawState;
        drawState.font = _currentFontSpriteBase;
        drawState.fontFlags = _currentFontFlags;

        return Impl::drawStringImpl(drawState, _ctx, rt, origin, colour, buffer, buffer, options);
    }

    Ui::Point TextRenderer::drawString(Ui::Point origin, AdvancedColour colour, StringId stringId, const TextDrawOptions& options)
    {
        return drawString(origin, colour, stringId, FormatArgumentsView{}, options);
    }

    Ui::Point TextRenderer::drawString(Ui::Point origin, AdvancedColour colour, std::string& str, const TextDrawOptions& options)
    {
        if (options.ticker || options.wrap != TextWrapMode::none)
        {
            str.reserve(str.size() + 2);
            return drawString(origin, colour, str.data(), options);
        }
        return drawString(origin, colour, str.c_str(), options);
    }

    Ui::Point TextRenderer::drawString(Ui::Point origin, AdvancedColour colour, const std::string& str, const TextDrawOptions& options)
    {
        if (options.ticker || options.wrap != TextWrapMode::none)
        {
            std::string buffer = str;
            buffer.reserve(buffer.size() + 2);
            return drawString(origin, colour, buffer.data(), options);
        }
        return drawString(origin, colour, str.c_str(), options);
    }

    Ui::Point TextRenderer::drawString(Ui::Point origin, AdvancedColour colour, std::string&& str, const TextDrawOptions& options)
    {
        if (options.ticker || options.wrap != TextWrapMode::none)
        {
            str.reserve(str.size() + 2);
            return drawString(origin, colour, str.data(), options);
        }
        return drawString(origin, colour, str.c_str(), options);
    }

    TextMetrics TextRenderer::measureString(Font font, const char* str, const TextMeasureOptions& options)
    {
        return Impl::measureStringImpl(font, str, const_cast<char*>(str), options);
    }

    TextMetrics TextRenderer::measureString(Font font, char* str, const TextMeasureOptions& options)
    {
        return Impl::measureStringImpl(font, str, str, options);
    }

    TextMetrics TextRenderer::measureString(Font font, StringId stringId, FormatArgumentsView args, const TextMeasureOptions& options)
    {
        char buffer[512];
        StringManager::formatString(buffer, std::size(buffer), stringId, args);
        return Impl::measureStringImpl(font, buffer, buffer, options);
    }

    TextMetrics TextRenderer::measureString(Font font, std::string& str, const TextMeasureOptions& options)
    {
        if (options.mode == TextMeasureMode::wrap || options.mode == TextMeasureMode::clip)
        {
            str.reserve(str.size() + 2);
            return Impl::measureStringImpl(font, str.c_str(), str.data(), options);
        }
        return Impl::measureStringImpl(font, str.c_str(), nullptr, options);
    }

    TextMetrics TextRenderer::measureString(Font font, const std::string& str, const TextMeasureOptions& options)
    {
        if (options.mode == TextMeasureMode::wrap || options.mode == TextMeasureMode::clip)
        {
            std::string buffer = str;
            buffer.reserve(buffer.size() + 2);
            return Impl::measureStringImpl(font, buffer.c_str(), buffer.data(), options);
        }
        return Impl::measureStringImpl(font, str.c_str(), nullptr, options);
    }

    TextMetrics TextRenderer::measureString(Font font, std::string&& str, const TextMeasureOptions& options)
    {
        if (options.mode == TextMeasureMode::wrap || options.mode == TextMeasureMode::clip)
        {
            str.reserve(str.size() + 2);
            return Impl::measureStringImpl(font, str.c_str(), str.data(), options);
        }
        return Impl::measureStringImpl(font, str.c_str(), nullptr, options);
    }

    uint16_t TextRenderer::getLineHeight(Font font)
    {
        return Impl::getLineHeight(font);
    }

    uint16_t TextRenderer::getSmallerLineHeight(Font font)
    {
        return Impl::getSmallerLineHeight(font);
    }
}
