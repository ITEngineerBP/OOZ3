#include "Theme.h"

#include "BinaryData.h"

namespace ooz3::theme
{
namespace
{
    juce::Typeface::Ptr load (const char* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }

    juce::Font make (const juce::Typeface::Ptr& tf, float size)
    {
        return juce::Font (juce::FontOptions (tf).withPointHeight (size));
    }
}

juce::Typeface::Ptr typeface()
{
    static auto tf = load (BinaryData::BarlowSemiCondensedMedium_ttf, BinaryData::BarlowSemiCondensedMedium_ttfSize);
    return tf;
}

juce::Font medium (float size) { return make (typeface(), size); }

juce::Font semi (float size)
{
    static auto tf = load (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize);
    return make (tf, size);
}

juce::Font bold (float size)
{
    static auto tf = load (BinaryData::BarlowSemiCondensedBold_ttf, BinaryData::BarlowSemiCondensedBold_ttfSize);
    return make (tf, size);
}
} // namespace ooz3::theme
