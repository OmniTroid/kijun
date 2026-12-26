// expect: ill-formed
// [expr.typeid]/5, [class.temporary]/1: the prvalue operand of typeid is materialized, and though its creation
// is unevaluated the temporary's destructor, deleted here, is potentially invoked ([class.dtor]/14)
#include <typeinfo>
struct X { ~X() = delete; };
int main() { return typeid(X{}) == typeid(X) ? 0 : 1; }
