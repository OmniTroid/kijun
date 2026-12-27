// expect: exit 21
// [class.temporary]/6: a dynamic_cast converting, without a user-defined conversion, a glvalue operand that is a
// temporary expression (a static_cast's result) to a glvalue referring to a subobject of its object: the temporary
// lives as long as the reference, destroyed after x is read
int t = 0;
struct B { virtual ~B() { t = t * 10 + 1; } };
struct D : B { ~D() { t = t * 10 + 2; } };
int main() {
  int x;
  { const B& r = dynamic_cast<const B&>(static_cast<const D&>(D{})); x = t; (void)r; }
  return x * 100 + t;
}
