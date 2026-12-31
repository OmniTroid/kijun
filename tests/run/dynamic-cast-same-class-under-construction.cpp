// expect: exit 0
// [class.cdtor]/6, [basic.life]/7 (S75): in the constructor body and the destructor the object is under construction or
// destruction, and the static type of the operand is the constructor's or destructor's own class, so a dynamic_cast to its own
// class and to a base class is defined
struct A { int a = 1; };
struct B : A {
  B();
  ~B();
  int seen = 0;
};
int done;
B::B() { B* p = dynamic_cast<B*>(this); A* q = dynamic_cast<A*>(this); seen = p == this && q == this ? 1 : 0; }
B::~B() { B& r = dynamic_cast<B&>(*this); done = &r == this ? 1 : 0; }
int main() {
  int s;
  { B b; s = b.seen; }
  return s == 1 && done == 1 ? 0 : 1;
}
