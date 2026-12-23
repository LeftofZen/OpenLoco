#pragma once

#include "DrawingContext.h"
#include "Font.h"
#include "Graphics/Gfx.h"
#include "Graphics/PaletteMap.h"
#include "Types.hpp"
#include <OpenLoco/Engine/Ui/Rect.hpp>
#include <cstdint>
#include <string>

namespace OpenLoco::Gfx
{
    class DrawingContext;

    // Make this maybe public?
    enum class TextDrawFlags : uint16_t
    {
        none = 0U,
        inset = (1U << 0),
        outline = (1U << 1),
        dark = (1U << 2),
        extraDark = (1U << 3),
    };
    OPENLOCO_ENABLE_ENUM_OPERATORS(TextDrawFlags);

    enum class TextAlign : uint8_t
    {
        left = 0,
        centre,
        right,
    };

    enum class TextWrapMode : uint8_t
    {
        none = 0,
        wrap,
        clip,
    };

    enum class TextMeasureMode : uint8_t
    {
        width = 0,
        maxWidth,
        newLinedWidth,
        wrap,
        clip,
    };

    struct TextDrawOptions
    {
        TextAlign align{ TextAlign::left };
        TextWrapMode wrap{ TextWrapMode::none };
        int32_t width{};
        bool underline{};
        bool preWrapped{};
        int32_t lineCount{};
        const int8_t* yOffsets{};
        bool ticker{};
        int32_t tickerLines{};
        int32_t tickerCharacters{};
    };

    struct TextMeasureOptions
    {
        TextMeasureMode mode{ TextMeasureMode::width };
        int32_t width{};
    };

    struct TextMetrics
    {
        uint16_t width{};
        uint16_t maxWidth{};
        uint16_t lineCount{};
    };

    class TextRenderer
    {
        DrawingContext& _ctx;
        TextDrawFlags _currentFontFlags{};
        Font _currentFontSpriteBase{ Font::medium_bold };

    public:
        TextRenderer(DrawingContext& ctx);

        Font getCurrentFont() const;

        void setCurrentFont(Font base);

        static uint16_t getLineHeight(Font font);
        static uint16_t getSmallerLineHeight(Font font);

        Ui::Point drawString(
            Ui::Point origin,
            AdvancedColour colour,
            const char* str,
            const TextDrawOptions& options = {});

        Ui::Point drawString(
            Ui::Point origin,
            AdvancedColour colour,
            char* str,
            const TextDrawOptions& options = {});

        Ui::Point drawString(
            Ui::Point origin,
            AdvancedColour colour,
            StringId stringId,
            FormatArgumentsView args = {},
            const TextDrawOptions& options = {});

        Ui::Point drawString(
            Ui::Point origin,
            AdvancedColour colour,
            StringId stringId,
            const TextDrawOptions& options);

        Ui::Point drawString(
            Ui::Point origin,
            AdvancedColour colour,
            std::string& str,
            const TextDrawOptions& options = {});

        Ui::Point drawString(
            Ui::Point origin,
            AdvancedColour colour,
            const std::string& str,
            const TextDrawOptions& options = {});

        Ui::Point drawString(
            Ui::Point origin,
            AdvancedColour colour,
            std::string&& str,
            const TextDrawOptions& options = {});

        static TextMetrics measureString(
            Font font,
            const char* str,
            const TextMeasureOptions& options = {});

        static TextMetrics measureString(
            Font font,
            char* str,
            const TextMeasureOptions& options = {});

        static TextMetrics measureString(
            Font font,
            StringId stringId,
            FormatArgumentsView args = {},
            const TextMeasureOptions& options = {});

        static TextMetrics measureString(
            Font font,
            std::string& str,
            const TextMeasureOptions& options = {});

        static TextMetrics measureString(
            Font font,
            const std::string& str,
            const TextMeasureOptions& options = {});

        static TextMetrics measureString(
            Font font,
            std::string&& str,
            const TextMeasureOptions& options = {});
    };
}
