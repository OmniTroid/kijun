import Cxx
/-! The implementation's headers (DESIGN.md, component 12) and the origin of tokens (build order,
step 1): what the preprocessor modes and the program's tokens see is as before S33. -/
namespace Cxx

open PP

/-- The preprocessor modes keep the search list they are given: the implementation's directory is not
in it, and no header of the library stops (`Config.forMode`). -/
theorem forMode_pp (cfg : Config) (lib : String) : cfg.forMode false lib = cfg := rfl

/-- In the phase-7 modes the implementation's directory comes after every `-I` directory. -/
theorem forMode_dirs (cfg : Config) (lib : String) : (cfg.forMode true lib).dirs = cfg.dirs ++ [lib] := rfl

/-- Without the implementation's directories, every directory of the search list is the program's. -/
theorem indexed_program (cfg : Config) (h : cfg.implFrom = none) :
    ∀ x ∈ cfg.indexed, x.2.2 = .program := by
  intro x hx
  simp only [Config.indexed, List.mem_map] at hx
  obtain ⟨⟨d, i⟩, _, rfl⟩ := hx
  simp [h]

/-- In the phase-7 modes the `-I` directories keep their places and stay the program's; the
implementation's directory, the last, is the implementation's. -/
theorem forMode_indexed (cfg : Config) (lib : String) (h : cfg.implFrom = none) :
    (cfg.forMode true lib).indexed =
      cfg.indexed ++ [(lib, cfg.dirs.length, .impl)] := by
  simp only [Config.forMode, Config.indexed, if_true, List.length_append, List.length_singleton]
  rw [List.range_succ, List.zip_append (by simp), List.map_append]
  congr 1
  · apply List.map_congr_left
    intro x hx
    have hi := List.mem_range.mp (List.of_mem_zip hx).2
    simp [h]
    omega
  · simp

/-- A file of the main source's origin keeps its tokens as lexed. -/
theorem withOrigin_main (ts : List Token) : withOrigin .main ts = ts := rfl

/-- [namespace.std]/1: for a token that is not of the implementation's headers, the stop is S24's. -/
theorem stdStop_program (n : String) (here : Lookup.ScopeId) (o : Origin) (h : o ≠ .impl) :
    Parse.stdStop n here o = (n == "std" && here == ⟨0⟩) := by
  have ho : (o != .impl) = true := by cases o <;> first | rfl | exact absurd rfl h
  simp [Parse.stdStop, ho]

/-- ... and every program token's origin is the main file's or the program's. -/
theorem stdStop_main (n : String) (here : Lookup.ScopeId) :
    Parse.stdStop n here .main = (n == "std" && here == ⟨0⟩) := stdStop_program n here .main (by decide)

end Cxx
