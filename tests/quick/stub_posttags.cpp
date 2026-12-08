// PostTag::text() alone, so the quick tests don't link all of posttags.cpp
// (and with it the gallery-dl and booru code).
#include "posttags.h"

namespace owl::library::post {

QString PostTag::text() const {
  return ns.isEmpty() ? name : ns + QLatin1Char(':') + name;
}

}  // namespace owl::library::post
