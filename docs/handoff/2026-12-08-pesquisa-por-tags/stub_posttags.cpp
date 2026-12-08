#include "posttags.h"
namespace owl::library::post {
QString PostTag::text() const { return ns.isEmpty() ? name : ns + QLatin1Char(':') + name; }
}
