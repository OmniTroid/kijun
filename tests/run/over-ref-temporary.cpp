// expect: exit 21
// [over.ics.ref]/2: a reference not bound directly has the sequence converting the argument to the
// referenced type, here int to long, a Conversion; an int prvalue binds const int& directly
// ([dcl.init.ref]/5.3)
int f(const int&) { return 1; }
int f(const long&) { return 2; }
int main() {
  long l = 4;
  return f(1) + f(l) * 10;
}
