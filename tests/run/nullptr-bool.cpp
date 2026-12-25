// expect: exit 3
// [dcl.init.general]/15, [conv.general]/4: direct-initialization and contextual conversion
int main() {
  bool b{nullptr};
  int r = 0;
  if (!b && !static_cast<bool>(nullptr)) r += 1;
  if (nullptr) r += 100;
  if (!nullptr && (nullptr ? 0 : 1)) r += 2;
  return r;
}
