# Patches to the recompilers

This port is built with **patched** copies of hedge-dev's
[XenonRecomp](https://github.com/hedge-dev/XenonRecomp) and
[XenosRecomp](https://github.com/hedge-dev/XenosRecomp) (both MIT). The patches are the
same ones the sibling port Case Zero uses, taken from its `patches/` at `5afe659`. They are
kept here so that anyone can rebuild this port.

| directory | patches | upstream base commit |
|---|---|---|
| `XenonRecomp/` | 18 | `ddd128bcca99fe8bfbb99bea583c972351fa6ace` |
| `XenosRecomp/` | 23 | `990d03b28a27b50277ee5d8d942e1c5f873869d1` |

```
git clone --recursive https://github.com/hedge-dev/XenonRecomp && cd XenonRecomp
git checkout ddd128bcca99fe8bfbb99bea583c972351fa6ace
git am /path/to/this/repo/patches/XenonRecomp/*.patch

git clone --recursive https://github.com/hedge-dev/XenosRecomp && cd XenosRecomp
git checkout 990d03b28a27b50277ee5d8d942e1c5f873869d1
git am /path/to/this/repo/patches/XenosRecomp/*.patch
```

Clone them into `~/GithubRepo/XenonRecomp` and `~/GithubRepo/XenosRecomp`, which is where
`runtime/CMakeLists.txt` looks by default, or pass `-DXENON_ROOT=` / `-DXENOS_ROOT=`.

**Checked here (2026-12-25):** both sets apply with `git am` to a fresh clone at the base,
and the resulting source trees are identical to the checkouts this port is built from.

What each patch is for is in its commit message. The ones that matter most to generated code:

* **0014** is the last patch the v1.1.2 build here had.
* **0016** makes a function that runs off its end continue into the next one, and logs an
  `ERROR:` line when there is none.
* **0017** computes `vmaddfp` and `vnmsubfp` with a single rounding.
* **0015** and **0018** do nothing while the recompiler options in `config/CaseWest.toml`
  are off, as they are.

**The CI builds do not use this directory.** They apply the older combined patches in
`tools/ci/`, which stop before 0014.

**XenonLive is not in this directory, and the build needs it.** The online layer
(`libxlive`, and the launcher's in-game overlay) comes from two separate public
repositories, cloned next to the recompilers:

```
git clone https://github.com/wivi514/XenonLive           # XLIVE_ROOT, required at configure time
git clone https://github.com/wivi514/XenonLive_Launcher  # XLIVE_LAUNCHER_ROOT, the overlay (optional)
```
