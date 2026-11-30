#ifndef FIXTURE_LAMP_H
#define FIXTURE_LAMP_H

#include "../qt.h"

/** The light. Kept in `lamp/<id>.json`. */
class Lamp : public QObject {
  Q_OBJECT

 public:
  /** Glows once for `ms` milliseconds. */
  void glow(int ms);
  /** Glows `times` times. Each lasts `ms` milliseconds. */
  void glow(int ms, int times);
  bool event(int e) override;

 private:
  int level_ = 0; /**< The level, 0 to 100. */
};

#endif  // FIXTURE_LAMP_H
