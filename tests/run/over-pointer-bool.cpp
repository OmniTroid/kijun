// expect: exit 12
// [over.ics.rank]/4.1: a conversion that does not convert a pointer to bool beats one that does, both
// being Conversions; the null pointer conversion of nullptr is a pointer conversion ([conv.ptr]/1),
// and std::nullptr_t does not convert to bool in copy-initialization ([conv.bool]/1)
int f(bool) { return 1; }
int f(void*) { return 2; }
int g(bool) { return 10; }
int g(int*) { return 20; }
int main() {
  int i = 0;
  return f(&i) + g(nullptr) - 10;
}
