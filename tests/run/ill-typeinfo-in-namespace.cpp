// expect: ill-formed (no diagnostic required)
// [using.headers]/3: a translation unit includes a header only outside of any declaration
namespace N {
#include <typeinfo>
}
int main() { return 0; }
