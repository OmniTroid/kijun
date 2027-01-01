// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [dcl.init.general]/5, /8, [basic.indet]/1 (S83; MODEL.md 9.1's S83 [D]): the byte of an automatic constexpr object of an empty
// class initialized by a constexpr function that returns a value-initialized E: the value-initialization zero-initializes it, its
// padding zero; the constant mode's result crosses as constituent values (a folded form, Env.foldObject), which do not record the
// padding, so its state is not known. Before S83 the folded form was taken for an aggregate initialization, and the read called
// erroneous (a false report)
struct E { };
constexpr E g() { return E(); }
int main() { constexpr E e = g(); const unsigned char* p = static_cast<const unsigned char*>(static_cast<const void*>(&e)); return *p + 7; }
