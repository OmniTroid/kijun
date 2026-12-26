// expect: undefined: a pointer to an object outside its lifetime converted to a pointer to a virtual base class or a base class of one [conv.ptr]/3, [basic.life]/7
// [conv.ptr]/3: pd points to an object of type D, cast back from void*, but after its destructor call
// started ([basic.life]/2) and finished: it is neither within its lifetime nor within its period of
// construction or destruction, so converting it to V* is undefined (the record of the dynamic type has
// no value, MODEL.md 14). Clang and GCC do not diagnose it at run time.
struct V { int v = 1; };
struct D : virtual V { int d = 2; ~D() {} };
void* keep = nullptr;
int g(void* p) { D* pd = static_cast<D*>(p); V* pv = pd; return pv != nullptr; }
struct H { D d; void* p; H() : p(&d) {} };
int main() {
  H* ph = nullptr;
  { H h; ph = &h; keep = h.p; }
  return g(keep) + (ph != nullptr);
}
