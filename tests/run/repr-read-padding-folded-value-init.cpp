// expect: exit 7
// [dcl.init.general]/5, /8, [dcl.constexpr]/4, [basic.indet]/1 (S83, S85; MODEL.md 9.1's and 9.2's S85 [D]s): the byte of an
// automatic constexpr object of an empty class initialized by a constexpr function that returns a value-initialized E: the
// value-initialization zero-initializes the result object, its padding zero; the constant mode's result object is the variable's,
// whose padding the boundary gives beside the constituent values (Eval.foldedPads), and the folded form writes it last. Before S85
// a stop (the folded form did not record the padding); before S83 the read was called erroneous (a false report)
struct E { };
constexpr E g() { return E(); }
int main() { constexpr E e = g(); const unsigned char* p = static_cast<const unsigned char*>(static_cast<const void*>(&e)); return *p + 7; }
