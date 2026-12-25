// expect: exit 127
// `this` in a default member initializer points to the object being initialized
// ([expr.prim.this]/5): a variable, an element, a member subobject, a temporary (the result
// object, [dcl.init.general]/16); a copy copies the pointer ([class.copy.ctor]/15)
struct Self {
  const Self* self = this;
  int v = 1;
  bool ok() const { return self == this; }
};
struct Holder { int pad; Self in; };
Self make() { return Self{}; }
bool param(Self s) { return s.v == 1; }
int main() {
  int r = 0;
  Self a;
  if (a.self == &a) r += 1;
  Self arr[3];
  if (arr[2].self == &arr[2] && arr[0].ok()) r += 2;
  Holder h;
  if (h.in.self == &h.in) r += 4;
  if (Self{}.ok() && Self().ok()) r += 8;
  Self b = Self{};          // the prvalue initializes b ([dcl.init.general]/16.6.1)
  if (b.ok()) r += 16;
  Self c = a;               // the copy has a's pointer
  if (c.self == &a && !c.ok()) r += 32;
  if (make().v == 1 && param(Self{})) r += 64;
  return r;
}
