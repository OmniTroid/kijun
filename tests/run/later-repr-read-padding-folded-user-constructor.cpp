// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [basic.indet]/1, [class.base.init]/9 (S83; MODEL.md 9.1's S83 [D]): the byte of an automatic constexpr object whose
// user-provided constexpr constructor default-initializes its member of an empty class: no zero-initialization, its padding
// erroneous; the folded form does not record it, so it is not known. Before S83 the folded form was taken for an aggregate
// initialization of a class that is not an aggregate, its padding zero, and the read gave 0 where it is erroneous
struct E { };
struct W { E e; constexpr W() {} };
int main() { constexpr W w; const unsigned char* p = static_cast<const unsigned char*>(static_cast<const void*>(&w)); return *p == 0 ? 0 : 1; }
