# QR Code generator (C++)

`qrcodegen.cpp` and `qrcodegen.hpp` from
[nayuki/QR-Code-generator](https://github.com/nayuki/QR-Code-generator) v1.8.0
(`cpp/`). MIT License (in each file's header), Copyright (c) Project Nayuki.

Aurore draws QR codes with it (`cadran/view/qr_view.cpp`, `ui::qr_dialog`).

## Local patches

`qrcodegen.cpp` only, to clear CodeQL alerts (2026-12-19); the output is the
same:

- mask application: `invert & !isFunction` becomes `invert && !isFunction`
  (both operands are `bool`);
- penalty scoring: the `int` factor is converted to `long` before it is
  multiplied by `PENALTY_N3` and `PENALTY_N4`, so the product cannot overflow
  as an `int`.

Upstream's v1.8.0 has neither change. Re-apply them when updating.
