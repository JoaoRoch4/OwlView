// SPDX-License-Identifier: BSD-3-Clause

// The index's mini project (tests/test_index.py): a header both units
// include, so its rows must land once however many units read it.

#ifndef A_H
#define A_H

/** Runs things. It has a second sentence. */
class A {
 public:
  /** Runs once. Then it stops. */
  void run();
  /** How many times it ran. */
  int count() const;
};

#endif  // A_H
