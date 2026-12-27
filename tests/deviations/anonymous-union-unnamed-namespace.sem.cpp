// expect: exit 7
// [class.union.anon]/1, /2: an anonymous union of an unnamed namespace, which has internal linkage
namespace { union { int a; float f; }; }
int main() {
  int r = 0;
  a = 3;
  if (a == 3) r += 1;
  f = 1.5f;
  if (f == 1.5f) r += 2;
  if ((void*)&a == (void*)&f) r += 4;
  return r;
}
