// SPDX-License-Identifier: BSD-3-Clause

#ifndef COLORS_H
#define COLORS_H

#include <qqmlregistration.h>

#include <QColor>
#include <QObject>
#include <QString>
#include <cstddef>

namespace owl::presentation::style {

/**
 * The app's palette (the user's requests of 2026-11-23: "cria a classe colors
 * que já armazena a paleta do app e do estilo vkashes", "coloca menos cores,
 * só as listadas na paleta do vkashes", "põe as cores dentro de um enum"):
 * the Vulkanic Ashes palette and nothing else, as the design canvas lists it
 * (https://claude.ai/artifact/DNCjt3whAMbhijz7EWqdQn, "Paleta"), one Color
 * each: the ash ramp, the Vulkan tones and the app's 26 roles, each with its
 * dark and its light value in one table. The theme (Preferences::theme:
 * Dark, Light, or as the system) picks which; Vice City and Monochrome are
 * the dark one but for a few colours of their own (kNeon, kGreys); the player
 * and what lies over pictures keep their dark values in both. Every colour the
 * app draws is one of these: C++ reads of(Color); QML the properties below
 * (Colors, and Config's colours, which forward to them), which notify when the
 * theme changes.
 */
class Colors : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  /** The light half in use. */
  Q_PROPERTY(bool light READ isLight NOTIFY changed FINAL)

  Q_PROPERTY(QColor ash50 READ ash50 NOTIFY changed FINAL)
  Q_PROPERTY(QColor ash100 READ ash100 NOTIFY changed FINAL)
  Q_PROPERTY(QColor ash200 READ ash200 NOTIFY changed FINAL)
  Q_PROPERTY(QColor ash300 READ ash300 NOTIFY changed FINAL)
  Q_PROPERTY(QColor ash400 READ ash400 NOTIFY changed FINAL)
  Q_PROPERTY(QColor ash500 READ ash500 NOTIFY changed FINAL)
  Q_PROPERTY(QColor ash600 READ ash600 NOTIFY changed FINAL)
  Q_PROPERTY(QColor ash800 READ ash800 NOTIFY changed FINAL)
  Q_PROPERTY(QColor ash900 READ ash900 NOTIFY changed FINAL)
  Q_PROPERTY(QColor vulkanNavy READ vulkanNavy NOTIFY changed FINAL)
  Q_PROPERTY(QColor vulkanDeep READ vulkanDeep NOTIFY changed FINAL)
  Q_PROPERTY(QColor vulkanIndigo READ vulkanIndigo NOTIFY changed FINAL)
  Q_PROPERTY(QColor vulkanBlue READ vulkanBlue NOTIFY changed FINAL)
  Q_PROPERTY(QColor vulkanPlum READ vulkanPlum NOTIFY changed FINAL)
  Q_PROPERTY(QColor vulkanViolet READ vulkanViolet NOTIFY changed FINAL)
  Q_PROPERTY(QColor vulkanMist READ vulkanMist NOTIFY changed FINAL)
  Q_PROPERTY(QColor navy READ navy CONSTANT FINAL)
  Q_PROPERTY(QColor clearGlass READ clearGlass CONSTANT FINAL)
  Q_PROPERTY(QColor darkGlass READ darkGlass CONSTANT FINAL)
  Q_PROPERTY(QColor mainColor READ mainColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor secondaryColor READ secondaryColor NOTIFY changed FINAL)
  Q_PROPERTY(
      QColor secondaryTextColor READ secondaryTextColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor dimTextColor READ dimTextColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor highlightColor READ highlightColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor activeColor READ activeColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor badgeColor READ badgeColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor drawerColor READ drawerColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor menuColor READ menuColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor dialogColor READ dialogColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor frameColor READ frameColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor fieldColor READ fieldColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor currentLineColor READ currentLineColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor pressedColor READ pressedColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor errorColor READ errorColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor warningColor READ warningColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor dialogScrimColor READ dialogScrimColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor overlayColor READ overlayColor CONSTANT FINAL)
  Q_PROPERTY(QColor playerColor READ playerColor CONSTANT FINAL)
  Q_PROPERTY(QColor playedStartColor READ playedStartColor NOTIFY changed FINAL)
  Q_PROPERTY(
      QColor playedMiddleColor READ playedMiddleColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor playedEndColor READ playedEndColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor glowStartColor READ glowStartColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor glowMiddleColor READ glowMiddleColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor glowEndColor READ glowEndColor NOTIFY changed FINAL)
  /** Whether those shine around them too: Vice City. */
  Q_PROPERTY(bool neon READ neon NOTIFY changed FINAL)
  Q_PROPERTY(QColor iconEdgeColor READ iconEdgeColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor iconFillColor READ iconFillColor NOTIFY changed FINAL)
  Q_PROPERTY(QColor videoColor READ videoColor CONSTANT FINAL)

 public:
  /** Every colour of the palette. */
  enum Color {
    /** The ash ramp: surfaces, inverted to white and pale greys in light. */
    Ash50,  /**< Below the ground: a drawer's depth. */
    Ash100, /**< The ground. */
    Ash200, /**< Dialogs. */
    Ash300, /**< Placeholders. */
    Ash400, /**< Menus, the highest surface. */
    Ash500, /**< Hairlines and borders. */
    Ash600, /**< Placeholder glyphs. */
    Ash800, /**< Progress. */
    Ash900, /**< The lightest mark. */
    /**
     * The Vulkan tones, the same in both themes: fills and glows, never
     * text.
     */
    VulkanNavy,   /**< The light from the top over dark. */
    VulkanDeep,   /**< What is selected, in dark. */
    VulkanIndigo, /**< A switch on; the glow's start. */
    VulkanBlue,   /**< A blue beside a violet. */
    VulkanPlum,
    VulkanViolet, /**< NEW and the counts; the glow's end. */
    VulkanMist,   /**< What is selected, in light; its light from the top. */
    Navy,         /**< The light theme's ink. */
    /**
     * The windows' glass, the same logic in both themes (the user's
     * requests of 2026-11-23: "troca o white de fundo por clearglass", "e
     * cria o darkglass com a mesma lógica"): a tone with its own alpha, so
     * what is behind shows through its blur; the slider's transparency on
     * top of it. Clear in light, dark in dark.
     */
    ClearGlass,
    DarkGlass,
    /** The app's roles. */
    MainColor,          /**< The ground of every screen. */
    SecondaryColor,     /**< Text and icons: white in dark, navy in light. */
    SecondaryTextColor, /**< Subtitles, counts, section labels, a dim name. */
    DimTextColor,       /**< The current value, a label, the rail's names. */
    HighlightColor,     /**< Progress and state, never an action. */
    ActiveColor,        /**< What is selected: the tab, the place, the chip. */
    BadgeColor,         /**< NEW and the counts, white text, both themes. */
    DrawerColor, /**< The drawers' and bars' tone: dark glass, clear glass. */
    MenuColor,   /**< The menus': ash-400 as dark glass, clear glass. */
    DialogColor, /**< The dialogs': ash-200 as dark glass, clear glass. */
    FrameColor,  /**< A frame with no picture yet. */
    FieldColor,  /**< A field (search, a name). */
    CurrentLineColor, /**< The current line; a pressed row, chip or hover. */
    PressedColor,     /**< A pressed button. */
    ErrorColor,       /**< Errors, as text. */
    WarningColor,     /**< Warnings, as text (the log window's amber). */
    DialogScrimColor, /**< Behind a dialog: always dark, lighter in light. */
    OverlayColor,     /**< Over pictures: dark in both themes. */
    PlayerColor,      /**< The player: dark in both themes. */
    /**
     * What has played, on the seek bar: from the blue of the player's
     * icons to their purple, lighter so it shows on the bar (the user,
     * 2026-12-23: "Azul e roxo"). The same in dark and light; to pink in
     * Vice City.
     */
    PlayedStartColor,
    PlayedMiddleColor,
    PlayedEndColor,
    /**
     * The glow along a window's top and under the open tab (gradient-edge):
     * indigo to violet in dark and light, the neon in Vice City.
     */
    GlowStartColor,
    GlowMiddleColor,
    GlowEndColor,
    /**
     * The player's and the file types' icons (Icons): the line around and
     * the purple inside, as the SVGs are drawn; greys in Monochrome.
     */
    IconEdgeColor,
    IconFillColor,
    /**
     * Behind the video: completely black, both themes (the user's request
     * of 2026-11-23: "deixa o fundo do vídeo completamente preto"), the one
     * pure black of the app, against its rule of none anywhere.
     */
    VideoColor,
  };
  Q_ENUM(Color)
  static constexpr std::size_t kCount = VideoColor + 1;

  /** A colour's two values. */
  struct Pair {
    QColor dark;
    QColor light;
  };

  explicit Colors(QObject* parent = nullptr);
  ~Colors() override;

  /**
   * Whether the light half is in use: Preferences::theme, or the system's
   * scheme when it says so. Read each time, so C++ and QML agree.
   */
  static bool lightTheme();
  /** color's value in the theme in use. */
  static QColor of(Color color);
  /** color in a dark theme's values, whatever half is in use. */
  static QColor darkOf(Color color);
  /** Both of color's values, those of Vice City and Monochrome aside. */
  static const Pair& pair(Color color);
  /**
   * color's dark value whatever the theme, for what lies on a surface dark
   * in both (the overlay over a picture, the player): QML's
   * Colors.dark(Colors.DimTextColor) on MediaTile's bar.
   */
  Q_INVOKABLE QColor dark(owl::presentation::style::Colors::Color color) const {
    return darkOf(color);
  }

  /**
   * The fill of a tag's namespace chip (the search bar's suggestions): a
   * Vulkan tone per namespace (creator, series, character, meta, rating),
   * the same in both themes, under white text (TagText); BadgeColor for
   * any other.
   */
  Q_INVOKABLE QColor tagColor(const QString& ns) const;

  bool isLight() const { return lightTheme(); }

  QColor ash50() const { return of(Ash50); }
  QColor ash100() const { return of(Ash100); }
  QColor ash200() const { return of(Ash200); }
  QColor ash300() const { return of(Ash300); }
  QColor ash400() const { return of(Ash400); }
  QColor ash500() const { return of(Ash500); }
  QColor ash600() const { return of(Ash600); }
  QColor ash800() const { return of(Ash800); }
  QColor ash900() const { return of(Ash900); }
  QColor vulkanNavy() const { return of(VulkanNavy); }
  QColor vulkanDeep() const { return of(VulkanDeep); }
  QColor vulkanIndigo() const { return of(VulkanIndigo); }
  QColor vulkanBlue() const { return of(VulkanBlue); }
  QColor vulkanPlum() const { return of(VulkanPlum); }
  QColor vulkanViolet() const { return of(VulkanViolet); }
  QColor vulkanMist() const { return of(VulkanMist); }
  QColor navy() const { return of(Navy); }
  QColor clearGlass() const { return of(ClearGlass); }
  QColor darkGlass() const { return of(DarkGlass); }
  QColor mainColor() const { return of(MainColor); }
  QColor secondaryColor() const { return of(SecondaryColor); }
  QColor secondaryTextColor() const { return of(SecondaryTextColor); }
  QColor dimTextColor() const { return of(DimTextColor); }
  QColor highlightColor() const { return of(HighlightColor); }
  QColor activeColor() const { return of(ActiveColor); }
  QColor badgeColor() const { return of(BadgeColor); }
  QColor drawerColor() const { return of(DrawerColor); }
  QColor menuColor() const { return of(MenuColor); }
  QColor dialogColor() const { return of(DialogColor); }
  QColor frameColor() const { return of(FrameColor); }
  QColor fieldColor() const { return of(FieldColor); }
  QColor currentLineColor() const { return of(CurrentLineColor); }
  QColor pressedColor() const { return of(PressedColor); }
  QColor errorColor() const { return of(ErrorColor); }
  QColor warningColor() const { return of(WarningColor); }
  QColor dialogScrimColor() const { return of(DialogScrimColor); }
  QColor overlayColor() const { return of(OverlayColor); }
  QColor playerColor() const { return of(PlayerColor); }
  QColor playedStartColor() const { return of(PlayedStartColor); }
  QColor playedMiddleColor() const { return of(PlayedMiddleColor); }
  QColor playedEndColor() const { return of(PlayedEndColor); }
  QColor glowStartColor() const { return of(GlowStartColor); }
  QColor glowMiddleColor() const { return of(GlowMiddleColor); }
  QColor glowEndColor() const { return of(GlowEndColor); }
  QColor iconEdgeColor() const { return of(IconEdgeColor); }
  QColor iconFillColor() const { return of(IconFillColor); }
  static bool neon();
  /** Nothing has a colour, the player's icons included. */
  static bool monochrome();
  QColor videoColor() const { return of(VideoColor); }

 signals:
  /** The theme changed: every colour may have. */
  void changed();
};

}  // namespace owl::presentation::style

#endif  // COLORS_H
