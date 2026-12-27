// SPDX-License-Identifier: BSD-3-Clause

#ifndef DRAWWINDOWS_H
#define DRAWWINDOWS_H

#include <QtQml/qqmlengine.h>
#include <qqmlregistration.h>

#include <QColor>
#include <QList>
#include <QObject>
#include <QPointF>

#include "draw.h"
#include "lamp.h"
#include "staticvalues.h"

namespace owl::presentation::style {

/**
 * Every window of the app (dialogs, menus, the drawers and the settings,
 * the bars floating over lists) as the Vulkanic Ashes' frosted glass, with
 * one set of parameters (the user's request of 2026-11-23: "sem mais cada
 * janela uma classe isolada"): what is behind, blurred, under the window's
 * tone, as much of it showing through as Settings → Appearance's slider says
 * (Preferences::glassTransparency), the same for all; the sheen and the lit
 * edges from the app's one lamp (Lamp: the top right corner). The kinds below
 * only say their shape, tone, shadow and light. GlassSurface draws one.
 */
class DrawWindows : public owl::presentation::style::Draw {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("DrawWindows is abstract: use DrawDialog, DrawMenu…")
  /**
   * Settings → Appearance: the glass at all, its blur, and the lamp's
   * light on it (lit: the light, the sheen and the lit edges).
   */
  Q_PROPERTY(bool glass READ glass NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool blurs READ blurs NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool lit READ lit NOTIFY styleChanged FINAL)
  /**
   * The surface over the blur: the tone, as translucent as the slider says;
   * opaqueTone with the glass off.
   */
  Q_PROPERTY(QColor tint READ tint NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor opaqueTone READ opaqueTone NOTIFY styleChanged FINAL)
  /**
   * What lies under the blur: the window's own ground (the sharp backdrop
   * stays drawn under a window, and the blur keeps its alpha, so wherever
   * what is behind was transparent it showed through sharp).
   */
  Q_PROPERTY(QColor baseColor READ baseColor NOTIFY styleChanged FINAL)
  /**
   * How far the blur reaches, in px: what is behind is captured this far
   * past the window's sides, so its edges blur what lies around them, not
   * the void (2026-11-23: at 32 stripes 40 px apart still showed through).
   */
  Q_PROPERTY(qreal reach READ reach CONSTANT FINAL)
  /** The blurred colours' saturation (MultiEffect's, -1 to 1). */
  Q_PROPERTY(qreal saturation READ saturation CONSTANT FINAL)
  /**
   * Lit from the lamp's corner (Light): a gradient from lightColor, gone
   * lightReach dp along the lamp's way (0 none).
   */
  Q_PROPERTY(QColor lightColor READ lightColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal lightReach READ lightReach CONSTANT FINAL)
  /**
   * The sheen: white light from the lamp's corner along the diagonal
   * (gradient-glass-sheen), its stops from the corner (0) to the shorter
   * side's length (1).
   */
  Q_PROPERTY(QList<owl::presentation::style::GlassStep> sheen READ sheen
                 CONSTANT FINAL)
  /**
   * The lit edges, the top and the lamp's side (Glow), where the light
   * comes from (shadow-glass-edge).
   */
  Q_PROPERTY(QColor edgeColor READ edgeColor NOTIFY styleChanged FINAL)
  /**
   * The glow along the top (gradient-edge), from one end to the other, and
   * how thick (0: none). EdgeGlow draws it, over the window's own layers.
   */
  Q_PROPERTY(QColor glowStart READ glowStart NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor glowMiddle READ glowMiddle NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor glowEnd READ glowEnd NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal glowWidth READ glowWidth CONSTANT FINAL)
  /**
   * A window that takes every touch while it shows (Popup.modal): one
   * outside only closes it, never reaching what is behind.
   */
  Q_PROPERTY(bool modal READ modal CONSTANT FINAL)

 public:
  explicit DrawWindows(QObject* parent = nullptr);
  ~DrawWindows() override;

  bool glass() const;
  bool blurs() const;
  bool lit() const;
  QColor tint() const;
  /** The glass off: the window's own opaque surface. */
  virtual QColor opaqueTone() const;
  QColor baseColor() const;
  qreal reach() const { return 64; }
  qreal saturation() const { return 0.4; }
  virtual QColor lightColor() const { return Qt::transparent; }
  virtual qreal lightReach() const { return 0; }
  QList<GlassStep> sheen() const;
  virtual QColor edgeColor() const;
  QColor glowStart() const;
  QColor glowMiddle() const;
  QColor glowEnd() const;
  virtual qreal glowWidth() const { return 0; }
  virtual bool modal() const { return false; }
};

/**
 * The parent of every modal's kind, a child of Draw through DrawWindows (the
 * user, 2026-12-22: "cria uma classe filha de draw, chamada modal, que ela
 * vai ser a base para todos os modais do programa. E todos os modais ficam
 * padronizados"): the dialogs and the menus. A modal takes every touch while
 * it is open: outside, a tap only closes it, and nothing behind moves.
 * Popup.modal alone didn't: a drag that began on a list inside the modal
 * still reached the DragHandlers and PinchHandlers behind it (Qt looks for
 * them under the finger, whatever the popup took). So each modal says while
 * it is open (setOpen()), and Modals.open switches what is behind off.
 */
class DrawModal : public DrawWindows {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("DrawModal is abstract: use DrawDialog, DrawMenu…")
  /** The modal takes the touches; its popup sets it: a dialog while it
   * shows, a menu until letGo(). */
  Q_PROPERTY(bool open READ open WRITE setOpen NOTIFY openChanged FINAL)

 public:
  using DrawWindows::DrawWindows;
  ~DrawModal() override;

  bool modal() const final { return true; }
  bool open() const { return open_; }
  void setOpen(bool open);
  /**
   * A menu starts to close: open turns false in the next turn of the event
   * loop, its fade not waited for. Not at once: the press that closed it is
   * still on its way, and would reach what is behind.
   */
  Q_INVOKABLE void letGo();

 signals:
  void openChanged();

 private:
  bool open_ = false;
  bool letting_go_ = false;
};

/**
 * Whether a modal is open (a menu may open over a dialog): what lies behind
 * binds its `enabled` to it. One for the whole app.
 */
class Modals : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool open READ open NOTIFY openChanged FINAL)

 public:
  static Modals* instance();
  /** The same one for every QML engine, and never the engine's to delete. */
  static Modals* create(QQmlEngine* qml, QJSEngine* js);

  bool open() const { return count_ > 0; }

 signals:
  void openChanged();

 private:
  friend class DrawModal;

  Modals() = default;
  void add(int by);

  int count_ = 0;
};

/**
 * A dialog (README §5: AppDialog's, the settings' cards), the highest
 * window: corners of 16, a deep shadow, lit from the top by vulkan-navy
 * (gradient-dialog).
 */
class DrawDialog : public owl::presentation::style::DrawModal {
  Q_OBJECT
  QML_ELEMENT

 public:
  using DrawModal::DrawModal;
  qreal radius() const override { return StaticValues::kDialogRadius; }
  QColor tone() const override;
  qreal depth() const override { return StaticValues::kDialogDepth; }
  QColor lightColor() const override;
  qreal lightReach() const override { return 120; }
};

/**
 * The tags window (TagWindow.qml, the canvas "OwlView · Janela de Tags"):
 * a dialog's glass, light and shadow, its corners of 16, in the canvas's
 * shape (at most 324 dp wide and 680 high).
 */
class DrawTagWindow : public owl::presentation::style::DrawDialog {
  Q_OBJECT
  QML_ELEMENT

 public:
  using DrawDialog::DrawDialog;
};

/**
 * The log window (LogWindow.qml, docs/superpowers/specs/2026-12-14-janela-
 * de-log-design.md §5): a dialog's glass, light and shadow, its corners of
 * 16; wider than the tags window, for the log's long lines.
 */
class DrawLogWindow : public owl::presentation::style::DrawDialog {
  Q_OBJECT
  QML_ELEMENT

 public:
  using DrawDialog::DrawDialog;
};

/**
 * The profiler's window (ProfilerWindow.qml): as the log's, wide for the
 * graph's narrow blocks and the call stacks' long lines.
 */
class DrawProfilerWindow : public owl::presentation::style::DrawDialog {
  Q_OBJECT
  QML_ELEMENT

 public:
  using DrawDialog::DrawDialog;
};

/**
 * A menu (README §11: the item's menu, the sort and view menus): ash-400,
 * corners of 4, a shadow close under it.
 */
class DrawMenu : public owl::presentation::style::DrawModal {
  Q_OBJECT
  QML_ELEMENT

 public:
  using DrawModal::DrawModal;
  qreal radius() const override { return StaticValues::kMenuRadius; }
  QColor tone() const override;
  qreal depth() const override { return StaticValues::kMenuDepth; }
};

/**
 * The menus a held thing opens (README §11), the parent of their kinds (the
 * user's request of 2026-11-28): a menu's glass, as DrawMenu's (ash-400,
 * corners of 4), and the rows ItemActions.qml had by hand: 280 dp wide,
 * kept 8 dp inside the window, 8 dp above and below its rows; the thing's
 * name in a first row over a divider; rows of 48 dp, a 56 dp column for an
 * icon of 24, text of 16 kept 16 dp from the sides. Modal, and a shadow
 * that shows (AutorTodo, "menu de contexto sem sombra e modal", 2026-11-28:
 * with a shadow and modal): DrawMenu's, black at 60 % and soft over 32 dp,
 * was lost on the dark ground (`#121212`) and under the translucent glass;
 * this one is denser, grows 4 dp past the menu and falls 16 dp away
 * from the lamp (Shadow).
 * The sort and view menus are not context menus: they stay DrawMenu.
 */
class DrawContextMenu : public owl::presentation::style::DrawModal {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE(
      "DrawContextMenu is abstract: use DrawItemMenu or DrawVideoMenu")
  Q_PROPERTY(qreal menuWidth READ menuWidth CONSTANT FINAL)
  Q_PROPERTY(qreal margins READ margins CONSTANT FINAL)
  Q_PROPERTY(qreal padding READ padding CONSTANT FINAL)
  Q_PROPERTY(qreal rowHeight READ rowHeight CONSTANT FINAL)
  Q_PROPERTY(qreal iconColumn READ iconColumn CONSTANT FINAL)
  Q_PROPERTY(qreal iconSize READ iconSize CONSTANT FINAL)
  Q_PROPERTY(qreal textSize READ textSize CONSTANT FINAL)
  Q_PROPERTY(qreal sidePadding READ sidePadding CONSTANT FINAL)

 public:
  using DrawModal::DrawModal;
  qreal radius() const override { return StaticValues::kMenuRadius; }
  QColor tone() const override;
  qreal depth() const override { return StaticValues::kContextMenuDepth; }
  qreal shadowStrength() const override {
    return StaticValues::kContextMenuShadowStrength;
  }
  qreal shadowSpread() const override {
    return StaticValues::kContextMenuShadowSpread;
  }

  virtual qreal menuWidth() const { return 280; }
  qreal margins() const { return 8; }
  qreal padding() const { return 8; }
  qreal rowHeight() const { return 48; }
  qreal iconColumn() const { return 56; }
  qreal iconSize() const { return 24; }
  qreal textSize() const { return 16; }
  qreal sidePadding() const { return 16; }
};

/**
 * A held item's menu: a file in the browser, an entry of a playlist, a tile
 * of the home screen, a tab, a download (ItemActions and the others).
 */
class DrawItemMenu : public owl::presentation::style::DrawContextMenu {
  Q_OBJECT
  QML_ELEMENT

 public:
  using DrawContextMenu::DrawContextMenu;
};

/**
 * The paused video's menu (a hold on the player) and its submenus, the
 * aspect's: over the picture, not a list, so a little wider, the choices'
 * names and the current one's check in one row.
 */
class DrawVideoMenu : public owl::presentation::style::DrawContextMenu {
  Q_OBJECT
  QML_ELEMENT

 public:
  using DrawContextMenu::DrawContextMenu;
  qreal menuWidth() const override { return 296; }
};

/**
 * A drawer from a side of the screen (MediaDrawer: the playlist's, the
 * file browser's), square, lit at its top (gradient-panel), deeper toward
 * the bottom (depth) and away from the lamp (shade, EasedShade), the edge's
 * glow along its top (gradient-edge). Its shadow falls away from the lamp
 * in portrait, as every shadow (Lamp, 2026-11-28; until then toward the
 * player, README §8), none in landscape, where it fills the screen.
 * Without the glass, nearly opaque in portrait (the video faint behind
 * it), opaque in landscape.
 */
class DrawPanel : public owl::presentation::style::DrawWindows {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(bool landscape READ landscape WRITE setLandscape NOTIFY
                 styleChanged FINAL)
  /** Its content's room from its sides and bottom, in dp. */
  Q_PROPERTY(qreal sideMargin READ sideMargin NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal bottomMargin READ bottomMargin NOTIFY styleChanged FINAL)
  /** Deeper toward the bottom: a gradient over its lower half to this. */
  Q_PROPERTY(QColor depthColor READ depthColor NOTIFY styleChanged FINAL)
  /** Deeper away from the lamp: EasedShade's darkest. */
  Q_PROPERTY(qreal shade READ shade CONSTANT FINAL)

 public:
  using DrawWindows::DrawWindows;
  qreal radius() const override { return 0; }
  QColor tone() const override;
  QColor opaqueTone() const override;
  qreal depth() const override {
    return landscape_ ? 0 : StaticValues::kPanelDepth;
  }
  QColor lightColor() const override;
  qreal lightReach() const override { return 160; }

  bool landscape() const { return landscape_; }
  void setLandscape(bool landscape);
  qreal sideMargin() const { return landscape_ ? 20 : 12; }
  qreal bottomMargin() const { return landscape_ ? 0 : 12; }
  QColor depthColor() const;
  qreal shade() const { return 0.7; }
  qreal glowWidth() const override { return 2; }

 private:
  bool landscape_ = false;
};

/**
 * A window filling the screen (SettingsPanel, the settings): square, no
 * shadow (nothing lies beside it), the panels' tone and their light from
 * the top, the edge's glow along its top; opaque without the glass.
 */
class DrawScreen : public owl::presentation::style::DrawWindows {
  Q_OBJECT
  QML_ELEMENT

 public:
  using DrawWindows::DrawWindows;
  qreal radius() const override { return 0; }
  QColor tone() const override;
  QColor opaqueTone() const override;
  QColor lightColor() const override;
  qreal lightReach() const override { return 160; }
  qreal glowWidth() const override { return 2; }
};

/**
 * A bar floating over a list (Home's rail and top line, a drawer's header):
 * square, the panels' tone; its shadow falls under it (BarShadow). Its
 * lines keep padding from its top and bottom, and spacing between them.
 */
class DrawBar : public owl::presentation::style::DrawWindows {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(qreal padding READ padding CONSTANT FINAL)
  Q_PROPERTY(qreal spacing READ spacing CONSTANT FINAL)

 public:
  using DrawWindows::DrawWindows;
  qreal radius() const override { return 0; }
  QColor tone() const override;
  qreal padding() const { return 6; }
  qreal spacing() const { return 6; }
};

/**
 * The surface under the player's controls (ControlsSurface; the user,
 * 2026-12-23: "Refaz o menu da barra seguindo a estética do app e configs"):
 * the app's glass in the player's tone, dark in both themes as the icons on
 * it are white. A bar across the bottom, square, with the settings' glow
 * along its top; or, floating, the rounded panel. Its shadow is
 * ShadowControls'. Never given a backdrop: a blur over a video would be made
 * again for each of its frames.
 */
class DrawControls : public owl::presentation::style::DrawWindows {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(
      bool floating READ floating WRITE setFloating NOTIFY styleChanged FINAL)

 public:
  using DrawWindows::DrawWindows;
  qreal radius() const override { return floating_ ? 22 : 0; }
  qreal depth() const override { return 0; }
  QColor tone() const override;
  QColor opaqueTone() const override;
  QColor edgeColor() const override;
  QColor lightColor() const override;
  qreal lightReach() const override { return 90; }
  qreal glowWidth() const override { return 2; }

  bool floating() const { return floating_; }
  void setFloating(bool floating);

 private:
  bool floating_ = false;
};

/**
 * The live statistics over the video (StatsPanel, FrameGraph draws it; the
 * user, 2026-12-24: "igual as estatísticas para nerd do YouTube"): the
 * floating controls' tone and light, dark in both themes. Its ground is as
 * dark as the controls' with the glass off, whatever the slider says: small
 * text over a video that moves, with no blur between. It is no modal: the
 * video goes on under it and takes the touches around it.
 */
class DrawStats : public owl::presentation::style::DrawControls {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QColor ground READ ground CONSTANT FINAL)
  /** The graph: a frame on time, a late one, and the time each should take. */
  Q_PROPERTY(QColor barColor READ barColor CONSTANT FINAL)
  Q_PROPERTY(QColor lateColor READ lateColor CONSTANT FINAL)
  Q_PROPERTY(QColor lineColor READ lineColor CONSTANT FINAL)
  Q_PROPERTY(qreal graphHeight READ graphHeight CONSTANT FINAL)
  /** Its text's room from its sides, and between its lines. */
  Q_PROPERTY(qreal padding READ padding CONSTANT FINAL)
  Q_PROPERTY(qreal spacing READ spacing CONSTANT FINAL)
  /** A line's name, before its value. */
  Q_PROPERTY(qreal labelWidth READ labelWidth CONSTANT FINAL)
  /** As wide as it gets with one column of lines, and with two. */
  Q_PROPERTY(qreal columnWidth READ columnWidth CONSTANT FINAL)
  Q_PROPERTY(qreal wideWidth READ wideWidth CONSTANT FINAL)

 public:
  using DrawControls::DrawControls;
  qreal radius() const override { return 14; }
  QColor ground() const { return opaqueTone(); }
  QColor barColor() const;
  QColor lateColor() const;
  QColor lineColor() const;
  qreal graphHeight() const { return 44; }
  qreal padding() const { return 12; }
  qreal spacing() const { return 4; }
  qreal labelWidth() const { return 84; }
  qreal columnWidth() const { return 344; }
  qreal wideWidth() const { return 560; }
};

}  // namespace owl::presentation::style

#endif  // DRAWWINDOWS_H
