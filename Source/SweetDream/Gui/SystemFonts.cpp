#include <SweetDream/Gui/SystemFonts.h>

namespace sd
{
namespace
{

// Families are ordered by preference. Variable fonts only provide the style of their default
// instance, as the stb_truetype rasterizer ignores variation axes; among monospaced fonts,
// families with every style in its own file therefore come first, so that all styles share
// one column width.
//
// A language other than English has one list for both spacings: the full-width characters of
// most of its fonts share one advance, which FontLibrary measures. A font that narrows some
// of them for UI text, such as Yu Gothic UI, is therefore followed by one that does not.
#if defined(_WIN32)

constexpr SystemFontFamily EnglishFamilies[] = {
    {{u8"segoeui.ttf"}, {u8"segoeuib.ttf"}, {u8"segoeuii.ttf"}, {u8"segoeuiz.ttf"}},
    {{u8"tahoma.ttf"}, {u8"tahomabd.ttf"}},
    {{u8"arial.ttf"}, {u8"arialbd.ttf"}, {u8"ariali.ttf"}, {u8"arialbi.ttf"}},
};
constexpr SystemFontFamily EnglishMonospacedFamilies[] = {
    {{u8"consola.ttf"}, {u8"consolab.ttf"}, {u8"consolai.ttf"}, {u8"consolaz.ttf"}},
    {{u8"CascadiaMono.ttf"}},
    {{u8"lucon.ttf"}},
    {{u8"cour.ttf"}, {u8"courbd.ttf"}, {u8"couri.ttf"}, {u8"courbi.ttf"}},
};
constexpr SystemFontFamily SimplifiedChineseFamilies[] = {
    {{u8"msyh.ttc", "MicrosoftYaHeiUI"}, {u8"msyhbd.ttc", "MicrosoftYaHeiUI-Bold"}},
    {{u8"msyh.ttf"}, {u8"msyhbd.ttf"}},
    {{u8"simhei.ttf"}},
    {{u8"simsun.ttc", "SimSun"}},
};
constexpr SystemFontFamily TraditionalChineseFamilies[] = {
    {{u8"msjh.ttc", "MicrosoftJhengHeiUIRegular"}, {u8"msjhbd.ttc", "MicrosoftJhengHeiUIBold"}},
    {{u8"msjh.ttf"}, {u8"msjhbd.ttf"}},
    {{u8"mingliu.ttc"}},
};
constexpr SystemFontFamily JapaneseFamilies[] = {
    {{u8"YuGothM.ttc", "YuGothicUI-Regular"}, {u8"YuGothB.ttc", "YuGothicUI-Bold"}},
    {{u8"YuGothM.ttc", "YuGothic-Medium"}, {u8"YuGothB.ttc", "YuGothic-Bold"}},
    {{u8"meiryo.ttc", "MeiryoUI"}, {u8"meiryob.ttc", "MeiryoUI-Bold"}},
    {{u8"meiryo.ttc", "Meiryo"}, {u8"meiryob.ttc", "Meiryo-Bold"}},
    {{u8"msgothic.ttc", "MS-UIGothic"}},
    {{u8"msgothic.ttc", "MS-Gothic"}},
};
constexpr SystemFontFamily KoreanFamilies[] = {
    {{u8"malgun.ttf"}, {u8"malgunbd.ttf"}},
    {{u8"gulim.ttc"}},
};

#elif defined(__APPLE__)

constexpr SystemFontFamily EnglishFamilies[] = {
    {{u8"SFNS.ttf"}, {}, {u8"SFNSItalic.ttf"}},
    {{u8"HelveticaNeue.ttc", "HelveticaNeue"},
     {u8"HelveticaNeue.ttc", "HelveticaNeue-Bold"},
     {u8"HelveticaNeue.ttc", "HelveticaNeue-Italic"},
     {u8"HelveticaNeue.ttc", "HelveticaNeue-BoldItalic"}},
    {{u8"Helvetica.ttc", "Helvetica"},
     {u8"Helvetica.ttc", "Helvetica-Bold"},
     {u8"Helvetica.ttc", "Helvetica-Oblique"},
     {u8"Helvetica.ttc", "Helvetica-BoldOblique"}},
    {{u8"Geneva.ttf"}},
};
constexpr SystemFontFamily EnglishMonospacedFamilies[] = {
    {{u8"Menlo.ttc", "Menlo-Regular"},
     {u8"Menlo.ttc", "Menlo-Bold"},
     {u8"Menlo.ttc", "Menlo-Italic"},
     {u8"Menlo.ttc", "Menlo-BoldItalic"}},
    {{u8"SFNSMono.ttf"}, {}, {u8"SFNSMonoItalic.ttf"}},
    {{u8"Monaco.ttf"}},
    {{u8"Courier New.ttf"},
     {u8"Courier New Bold.ttf"},
     {u8"Courier New Italic.ttf"},
     {u8"Courier New Bold Italic.ttf"}},
};
constexpr SystemFontFamily SimplifiedChineseFamilies[] = {
    {{u8"PingFang.ttc", "PingFangSC-Regular"}, {u8"PingFang.ttc", "PingFangSC-Semibold"}},
    {{u8"Hiragino Sans GB.ttc", "HiraginoSansGB-W3"},
     {u8"Hiragino Sans GB.ttc", "HiraginoSansGB-W6"}},
    {{u8"STHeiti Light.ttc", "STHeitiSC-Light"}},
};
constexpr SystemFontFamily TraditionalChineseFamilies[] = {
    {{u8"PingFang.ttc", "PingFangTC-Regular"}, {u8"PingFang.ttc", "PingFangTC-Semibold"}},
    {{u8"STHeiti Light.ttc", "STHeitiTC-Light"}},
    {{u8"Hiragino Sans GB.ttc", "HiraginoSansGB-W3"},
     {u8"Hiragino Sans GB.ttc", "HiraginoSansGB-W6"}},
};
constexpr SystemFontFamily JapaneseFamilies[] = {
    // "Hiragino Kaku Gothic W3.ttc" and "W6.ttc" in Japanese, escaped to be independent of
    // source encoding.
    {{u8"\u30D2\u30E9\u30AE\u30CE\u89D2\u30B4\u30B7\u30C3\u30AF W3.ttc", "HiraginoSans-W3"},
     {u8"\u30D2\u30E9\u30AE\u30CE\u89D2\u30B4\u30B7\u30C3\u30AF W6.ttc", "HiraginoSans-W6"}},
    {{u8"Hiragino Sans GB.ttc", "HiraginoSansGB-W3"},
     {u8"Hiragino Sans GB.ttc", "HiraginoSansGB-W6"}},
};
constexpr SystemFontFamily KoreanFamilies[] = {
    {{u8"AppleSDGothicNeo.ttc", "AppleSDGothicNeo-Regular"},
     {u8"AppleSDGothicNeo.ttc", "AppleSDGothicNeo-Bold"}},
    {{u8"AppleGothic.ttf"}},
};

#elif defined(__ANDROID__)

constexpr SystemFontFamily EnglishFamilies[] = {
    {{u8"Roboto-Regular.ttf"},
     {u8"Roboto-Bold.ttf"},
     {u8"Roboto-Italic.ttf"},
     {u8"Roboto-BoldItalic.ttf"}},
    {{u8"DroidSans.ttf"}, {u8"DroidSans-Bold.ttf"}},
};
constexpr SystemFontFamily EnglishMonospacedFamilies[] = {
    {{u8"RobotoMono-Regular.ttf"},
     {u8"RobotoMono-Bold.ttf"},
     {u8"RobotoMono-Italic.ttf"},
     {u8"RobotoMono-BoldItalic.ttf"}},
    {{u8"DroidSansMono.ttf"}},
};
constexpr SystemFontFamily SimplifiedChineseFamilies[] = {
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKSC-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKSC-Bold"}},
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKsc-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKsc-Bold"}},
    {{u8"DroidSansFallback.ttf"}},
};
constexpr SystemFontFamily TraditionalChineseFamilies[] = {
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKTC-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKTC-Bold"}},
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKtc-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKtc-Bold"}},
    {{u8"DroidSansFallback.ttf"}},
};
constexpr SystemFontFamily JapaneseFamilies[] = {
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKJP-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKJP-Bold"}},
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKjp-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKjp-Bold"}},
    {{u8"DroidSansFallback.ttf"}},
};
constexpr SystemFontFamily KoreanFamilies[] = {
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKKR-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKKR-Bold"}},
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKkr-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKkr-Bold"}},
    {{u8"DroidSansFallback.ttf"}},
};

#else

constexpr SystemFontFamily EnglishFamilies[] = {
    {{u8"NotoSans-Regular.ttf"},
     {u8"NotoSans-Bold.ttf"},
     {u8"NotoSans-Italic.ttf"},
     {u8"NotoSans-BoldItalic.ttf"}},
    {{u8"NotoSans[wght].ttf"}, {}, {u8"NotoSans-Italic[wght].ttf"}},
    {{u8"AdwaitaSans-Regular.ttf"}, {}, {u8"AdwaitaSans-Italic.ttf"}},
    {{u8"Inter-Regular.ttf"},
     {u8"Inter-Bold.ttf"},
     {u8"Inter-Italic.ttf"},
     {u8"Inter-BoldItalic.ttf"}},
    {{u8"Cantarell-Regular.otf"}, {u8"Cantarell-Bold.otf"}},
    {{u8"Ubuntu-R.ttf"}, {u8"Ubuntu-B.ttf"}, {u8"Ubuntu-RI.ttf"}, {u8"Ubuntu-BI.ttf"}},
    {{u8"DejaVuSans.ttf"},
     {u8"DejaVuSans-Bold.ttf"},
     {u8"DejaVuSans-Oblique.ttf"},
     {u8"DejaVuSans-BoldOblique.ttf"}},
    {{u8"LiberationSans-Regular.ttf"},
     {u8"LiberationSans-Bold.ttf"},
     {u8"LiberationSans-Italic.ttf"},
     {u8"LiberationSans-BoldItalic.ttf"}},
    {{u8"FreeSans.ttf"},
     {u8"FreeSansBold.ttf"},
     {u8"FreeSansOblique.ttf"},
     {u8"FreeSansBoldOblique.ttf"}},
};
constexpr SystemFontFamily EnglishMonospacedFamilies[] = {
    {{u8"DejaVuSansMono.ttf"},
     {u8"DejaVuSansMono-Bold.ttf"},
     {u8"DejaVuSansMono-Oblique.ttf"},
     {u8"DejaVuSansMono-BoldOblique.ttf"}},
    {{u8"AdwaitaMono-Regular.ttf"},
     {u8"AdwaitaMono-Bold.ttf"},
     {u8"AdwaitaMono-Italic.ttf"},
     {u8"AdwaitaMono-BoldItalic.ttf"}},
    {{u8"UbuntuMono-R.ttf"},
     {u8"UbuntuMono-B.ttf"},
     {u8"UbuntuMono-RI.ttf"},
     {u8"UbuntuMono-BI.ttf"}},
    {{u8"LiberationMono-Regular.ttf"},
     {u8"LiberationMono-Bold.ttf"},
     {u8"LiberationMono-Italic.ttf"},
     {u8"LiberationMono-BoldItalic.ttf"}},
    {{u8"NotoSansMono-Regular.ttf"}, {u8"NotoSansMono-Bold.ttf"}},
    {{u8"NotoSansMono[wght].ttf"}},
    {{u8"FreeMono.ttf"},
     {u8"FreeMonoBold.ttf"},
     {u8"FreeMonoOblique.ttf"},
     {u8"FreeMonoBoldOblique.ttf"}},
};
constexpr SystemFontFamily SimplifiedChineseFamilies[] = {
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKsc-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKsc-Bold"}},
    {{u8"NotoSansCJKsc-Regular.otf"}, {u8"NotoSansCJKsc-Bold.otf"}},
    {{u8"NotoSansSC-Regular.otf"}, {u8"NotoSansSC-Bold.otf"}},
    {{u8"NotoSansSC-Regular.ttf"}, {u8"NotoSansSC-Bold.ttf"}},
    {{u8"SourceHanSans-Regular.ttc", "SourceHanSansSC-Regular"},
     {u8"SourceHanSans-Bold.ttc", "SourceHanSansSC-Bold"}},
    {{u8"SourceHanSansSC-Regular.otf"}, {u8"SourceHanSansSC-Bold.otf"}},
    {{u8"SourceHanSansCN-Regular.otf"}, {u8"SourceHanSansCN-Bold.otf"}},
    {{u8"wqy-microhei.ttc"}},
    {{u8"wqy-zenhei.ttc"}},
    {{u8"DroidSansFallbackFull.ttf"}},
};
constexpr SystemFontFamily TraditionalChineseFamilies[] = {
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKtc-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKtc-Bold"}},
    {{u8"NotoSansCJKtc-Regular.otf"}, {u8"NotoSansCJKtc-Bold.otf"}},
    {{u8"NotoSansTC-Regular.otf"}, {u8"NotoSansTC-Bold.otf"}},
    {{u8"NotoSansTC-Regular.ttf"}, {u8"NotoSansTC-Bold.ttf"}},
    {{u8"SourceHanSans-Regular.ttc", "SourceHanSansTC-Regular"},
     {u8"SourceHanSans-Bold.ttc", "SourceHanSansTC-Bold"}},
    {{u8"SourceHanSansTC-Regular.otf"}, {u8"SourceHanSansTC-Bold.otf"}},
    {{u8"SourceHanSansTW-Regular.otf"}, {u8"SourceHanSansTW-Bold.otf"}},
    {{u8"wqy-microhei.ttc"}},
    {{u8"wqy-zenhei.ttc"}},
    {{u8"DroidSansFallbackFull.ttf"}},
};
constexpr SystemFontFamily JapaneseFamilies[] = {
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKjp-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKjp-Bold"}},
    {{u8"NotoSansCJKjp-Regular.otf"}, {u8"NotoSansCJKjp-Bold.otf"}},
    {{u8"NotoSansJP-Regular.otf"}, {u8"NotoSansJP-Bold.otf"}},
    {{u8"NotoSansJP-Regular.ttf"}, {u8"NotoSansJP-Bold.ttf"}},
    {{u8"SourceHanSans-Regular.ttc", "SourceHanSans-Regular"},
     {u8"SourceHanSans-Bold.ttc", "SourceHanSans-Bold"}},
    {{u8"SourceHanSans-Regular.otf"}, {u8"SourceHanSans-Bold.otf"}},
    {{u8"SourceHanSansJP-Regular.otf"}, {u8"SourceHanSansJP-Bold.otf"}},
    {{u8"ipagp.ttf"}},
    {{u8"VL-PGothic-Regular.ttf"}},
    {{u8"TakaoPGothic.ttf"}},
    {{u8"wqy-microhei.ttc"}},
    {{u8"DroidSansFallbackFull.ttf"}},
};
constexpr SystemFontFamily KoreanFamilies[] = {
    {{u8"NotoSansCJK-Regular.ttc", "NotoSansCJKkr-Regular"},
     {u8"NotoSansCJK-Bold.ttc", "NotoSansCJKkr-Bold"}},
    {{u8"NotoSansCJKkr-Regular.otf"}, {u8"NotoSansCJKkr-Bold.otf"}},
    {{u8"NotoSansKR-Regular.otf"}, {u8"NotoSansKR-Bold.otf"}},
    {{u8"NotoSansKR-Regular.ttf"}, {u8"NotoSansKR-Bold.ttf"}},
    {{u8"SourceHanSans-Regular.ttc", "SourceHanSansK-Regular"},
     {u8"SourceHanSans-Bold.ttc", "SourceHanSansK-Bold"}},
    {{u8"SourceHanSansK-Regular.otf"}, {u8"SourceHanSansK-Bold.otf"}},
    {{u8"SourceHanSansKR-Regular.otf"}, {u8"SourceHanSansKR-Bold.otf"}},
    {{u8"NanumGothic.ttf"}, {u8"NanumGothicBold.ttf"}},
    {{u8"UnDotum.ttf"}, {u8"UnDotumBold.ttf"}},
    {{u8"wqy-microhei.ttc"}},
    {{u8"DroidSansFallbackFull.ttf"}},
};

#endif

} // namespace

std::span<const SystemFontFamily> GetSystemFontFamilies(FontLanguage language, FontSpacing spacing)
{
    switch (language)
    {
    case FontLanguage::English:
        return (spacing == FontSpacing::Monospaced)
                   ? std::span<const SystemFontFamily>(EnglishMonospacedFamilies)
                   : EnglishFamilies;
    case FontLanguage::SimplifiedChinese:
        return SimplifiedChineseFamilies;
    case FontLanguage::TraditionalChinese:
        return TraditionalChineseFamilies;
    case FontLanguage::Japanese:
        return JapaneseFamilies;
    case FontLanguage::Korean:
        return KoreanFamilies;
    }
    return {};
}

} // namespace sd
