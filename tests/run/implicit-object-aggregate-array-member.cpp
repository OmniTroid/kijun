// expect: exit 0
// [intro.object]/13 (S68): an aggregate with an array member implicitly created in storage operator new returned
struct S { int a; int arr[3]; };
int main() {
  S* s = static_cast<S*>(operator new(sizeof(S)));
  s->a = 1;
  for (int i = 0; i < 3; ++i) s->arr[i] = i;
  int r = s->a + s->arr[2];
  operator delete(s);
  return r - 3;
}
