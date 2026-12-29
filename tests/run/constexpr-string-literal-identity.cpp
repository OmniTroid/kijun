// expect: exit 1
// [expr.const.core]/2, [basic.compound]/4, [expr.eq]/4, [expr.rel]/4, [expr.add]/5: pointers associated with one
// evaluation of a string-literal point into one string literal object, so constant evaluation compares and subtracts them
// as any pointers into one array (the draft's `b3`, `p == p`; before S54 every comparison of two pointers into string
// literal objects outside a call of a constexpr function was not in the reference yet, S41's [I]); pointers into the
// objects of two evaluations that could not be one object with both at one offset compare unequal (`b5`)
constexpr const char* p = "foo";
constexpr const char* q = p;
static_assert(p == q && !(p != q));
static_assert(p + 1 - q == 1);
static_assert(p != p + 1 && p < p + 1);
static_assert(p != "bar");
static_assert(p + 1 != "oo" + 1);
int main() { return p == q; }
