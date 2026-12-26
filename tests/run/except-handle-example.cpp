// expect: exit 15
// [except.handle]/3's example, its classes complete: the Overflow handler catches Overflow, the Matherr
// handler (by value, [except.handle]/15) Matherr and the classes publicly derived from it.
class Matherr { public: virtual void vf() {} int k = 0; };
class Overflow: public Matherr { public: Overflow() { k = 1; } };
class Underflow: public Matherr { public: Underflow() { k = 2; } };
class Zerodivide: public Matherr { public: Zerodivide() { k = 3; } };
void g(int i) {
  if (i == 0) throw Overflow();
  if (i == 1) throw Underflow();
  if (i == 2) throw Zerodivide();
  throw Matherr();
}
int f(int i) {
  try {
    g(i);
  } catch (Overflow oo) {
    return 10 + oo.k;
  } catch (Matherr mm) {
    return 20 + mm.k;
  }
  return 0;
}
int main() { return (f(0) == 11) + (f(1) == 22) * 2 + (f(2) == 23) * 4 + (f(3) == 20) * 8; }
