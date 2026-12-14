# Properties

All properties decide sites from SVF's final abstract execution state and the associated SVF IR. The verdicts are `proved` and `unproved`. An unproved site may satisfy the property. A reason describes the evidence AE exposed. A property is proved when all its sites are proved, including when the property has no sites.

## Reach

Include `verifier.h` and use these C macros and declarations. The assertion macros evaluate their arguments once. The checks are external declarations for analysis, so producing LLVM IR does not require a runtime.

| Spelling | Meaning |
|---|---|
| `verifier_assert(expr)` | Check that `expr` is true. The macro passes a normalized Boolean and its source line to `__verifier_assert`. |
| `verifier_eq(lhs, rhs)` | Check equality using C conversions. The macro passes the comparison, operands converted to `long long`, and the source line to `__verifier_eq`. |
| `verifier_unreachable()` | Mark an error site via `__verifier_unreachable`. |
| `reach_error()` | A direct call marks an error site, using the debug location. |
| `verifier_assume(expr)` | Continue only when `expr` holds. The macro lowers to a conditional branch with `abort()` on the false arm, since pinned SVF has no `__verifier_assume` intrinsic model. |
| `verifier_nondet_int()`, `verifier_nondet_uint()`, `verifier_nondet_llong()`, `verifier_nondet_char()`, `verifier_nondet_bool()` | External declarations for arbitrary inputs of the indicated types. |

| Final state at the site | Verdict | Reason |
|---|---|---|
| No recorded state | unproved | `ae-no-state` |
| An error site has a recorded state | unproved | `ae-reachable` |
| Assertion or equality condition is `[0, 0]` | unproved | `ae-must-fail-if-reached` |
| Assertion condition is `[1, 1]` | proved | `ae-condition-true` |
| Equality condition is `[1, 1]` and both operand intervals are the same finite singleton | proved | `ae-condition-true` |
| Other assertion or equality evidence | unproved | `ae-condition-unknown` |

The reach property does not infer unreachability from missing states. Assertions are observations in the verifier and do not constrain later checks.

The assume macro expresses a precondition in the input program. AE can still lose the condition when analyzing the continuation.

## Overflow

The sites are loads and stores represented by SVF statements and individual accesses at direct calls classified by SVF's `MEMCPY`, `MEMSET`, `STRCPY`, `STRCAT`, or `STRLEN` annotations or by the name `wcsncpy`. Recognized copies and concatenations have a destination write and a source read, and fills have a destination write. Annotated LLVM intrinsics follow the same rules. The verifier excludes synthetic call and return statements as individual load/store sites.

`STRLEN` calls (`strlen` and `wcslen`) have one `call-read` on argument 0 and no write. The read includes the terminating null character. Its byte length stays unknown, so a reached call normally reports `unproved` with `ae-length-unknown`.

The verifier checks `[offset, offset + length)` against `[0, size)` for every abstract target. A load or store uses the SVF byte size of its value type. A counted byte call uses the AE argument interval, with a maximum alone where the access can stop early. A proof uses the largest possible length and smallest possible object size. A definite violation requires a positive minimum length and a byte outside the largest possible object for every modeled offset.

The verifier recognizes `wcsncpy(dest, src, n)` by name regardless of SVF annotations. It writes exactly `n` wide characters because it pads with null characters, and reads at most `n` wide characters.

The verifier also recognizes direct calls to four bounded formatted output functions by name. Each contributes only a destination write. The verifier does not model reads of the format string or its arguments. Output can stop early, so the byte length ranges from zero to `n` for `snprintf` and `vsnprintf`, or zero to `n * wchar_size` for `swprintf` and `vswprintf`, where `n` is the second argument.

For `wcsncpy`, `wmemset`, `swprintf`, and `vswprintf`, the verifier multiplies AE's count interval by the module's `wchar_size` flag to obtain bytes. If that flag is missing or multiplication overflows, the length stays unknown.

The pinned AE string-length query can create field objects. Lengths requiring that query and indirect length arguments stay unknown.

Offsets are available for direct base addresses and single GEPs whose source is the direct address of one object. Sequential steps use the index interval at the GEP and the element's allocation stride. Struct steps use the field's byte offset from the target layout, including padding. Arithmetic keeps negative offsets and infinities and leaves potentially wrapping finite offsets unknown. For example, the dense, semi-sparse, and sparse fixtures leave a guarded external index unproved when AE supplies no useful bounds for the GEP index.

Fixed object sizes below SVF's `-field-limit` are exact. The verifier reads sizes at or above the limit as `[limit, +oo]` because SVF caps the reported size there. For a capped object, a range extending past the limit cannot establish `ae-out-of-bounds-if-reached` on the upper side. A range wholly before the object can still establish that reason.

Phi and pointer-copy inputs are followed and their per-object offsets joined. An unknown input or a cycle leaves the result unknown. A GEP on a phi is supported when all resolved offsets are zero. Other chained GEPs, pointers obtained through loads, and GEPs with ambiguous bases or unsupported layouts stay unknown. Heap sizes for `malloc` and `calloc` use their allocation-site AE operand intervals in bytes. Other heap allocators and variable-length stack allocations stay unknown.

| Final state at the site | Verdict | Reason |
|---|---|---|
| No recorded state | unproved | `ae-no-state` |
| AE exposes no resolvable object | unproved | `ae-object-unknown` |
| A call has no usable upper bound on length and the analysis cannot establish a definite violation | unproved | `ae-length-unknown` |
| A possible target has a modeled access range entirely outside the allowed bounds or crossing a bound for all its modeled offsets | unproved | `ae-out-of-bounds-if-reached` |
| Every modeled target's full access range fits | proved | `ae-in-bounds` |
| Other bounds evidence, including missing offsets, sizes or widths. | unproved | `ae-bounds-unknown` |

## Deref

The deref property checks that each pointer use targets a stack, global, heap or function object that AE has not marked freed. Its sites are the overflow sites plus indirect calls, and each has its own kind, so a load or store selected by both properties yields one overflow site and one deref site.

| Kind | Site | Pointer checked |
|---|---|---|
| `deref-load` | a load reported by overflow as `load` | the address operand |
| `deref-store` | a store reported by overflow as `store` | the address operand |
| `deref-call-read` | a source access reported by overflow as `call-read` | the source argument |
| `deref-call-write` | a destination access reported by overflow as `call-write` | the destination argument |
| `deref-indirect-call` | a call through a function pointer | the called pointer |

Call accesses include `callee` like their overflow counterparts. Pointer arithmetic is not a site. A GEP result is checked where it is used.

The verifier reads the pointer's abstract addresses at the site and classifies each raw address before resolving it to an object. Freed memory must be checked on the raw address, because SVF resolves a freed address to the black-hole object. A null target decides the site even when other targets are unknown.

| Final state at the site | Verdict | Reason |
|---|---|---|
| No recorded state | unproved | `ae-no-state` |
| The pointer has no address value, or its address set is empty | unproved | `ae-object-unknown` |
| A possible target is the null address | unproved | `ae-invalid-if-reached` |
| A possible target is freed | unproved | `ae-freed-if-reached` |
| An indirect-call target resolves to a non-function object | unproved | `ae-non-function-if-reached` |
| A possible target is the black hole or resolves to no object | unproved | `ae-deref-unknown` |
| Every possible target is a stack, global, heap or function object (only function objects for an indirect call) | proved | `ae-valid-target` |

Rows are checked in order, so a site reports the first matching reason. When an address set is available, `targets` records its cardinality as the interval `[n, n]`.

AE retains stack objects after their frames return, so this check misses dangling stack pointers. AE also drops null and black-hole base addresses at a GEP and maps freed ones to the black hole, so an indexed or field access such as `p[i]` or `p->f` can report `ae-valid-target` when `p` may be null or freed and another target is valid. A plain `*p` is not affected. When `p` is only null or only freed, the access is unproved, with reason `ae-object-unknown` or `ae-deref-unknown` instead of the null or freed reason. See [#24](https://github.com/ExcitedSpider/svf-ae-verifier/issues/24). An uninitialised pointer lowered to LLVM `undef` by `mem2reg` yields a black-hole address and reports `ae-deref-unknown`.

The table differs from SVF's `NullptrDerefDetector` in three ways:

- **Bottom is not uninitialised.** A bottom or empty value means AE has no information. In the sparse modes a def-site lookup that finds nothing also yields bottom, and the detector's test also matches integer values. Such sites report `ae-object-unknown`.
- **The black hole is unknown, not invalid.** SVF uses it for unmodelled external results and integer-to-pointer casts, and dense AE uses it for a pointer with no recorded value. Such sites report `ae-deref-unknown`.
- **Freed has its own reason.** AE's freed set only grows, joins by union, and holds one object per allocation site. After a `free` in a loop, a later allocation from the same site is reported as freed. `ae-freed-if-reached` keeps this over-approximation separate from null targets.

The verifier reads values only through queries that require a recorded value, so a missing value is never turned into a black hole. Invalid frees, double frees and leaks are out of scope.
