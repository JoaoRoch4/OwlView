// A stand-in for the Qt headers, outside src/ like the real ones.
#ifndef FIXTURE_QT_H
#define FIXTURE_QT_H

#define Q_OBJECT                     \
  static const int staticMetaObject; \
  virtual int qt_metacall(int);

class QObject {
 public:
  virtual ~QObject();
  virtual bool event(int);
};

#endif  // FIXTURE_QT_H
