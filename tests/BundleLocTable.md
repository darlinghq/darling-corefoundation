# Localized strings from .loctable tables

Build BundleLocTable.m against Foundation/CoreFoundation and run under Darling. It creates a temporary bundle with `Localizable.loctable` (en and de tables, two plural entries) and an `Other` table present both as `en.lproj/Other.strings` and `Other.loctable`, then checks default-language, explicit-localization, missing-key, plural-entry (its format, and the text for 1 and 4), `.loctable`-over-`.strings` (a QUIRK) and `.stringsdict`-over-`.loctable` precedence, missing-table and `NSBundle` lookups.

Without the conversion of plural entries the plural checks fail; without the merge of a `.stringsdict` beside a `.loctable` the two checks for it fail.
