//! Building the string table without duplicates.

use std::collections::HashMap;

/// Collects strings for [`Snapshot::strings`](crate::Snapshot::strings), storing each distinct
/// string once and handing out its index.
///
/// ```
/// let mut strings = docshot::StringTable::new();
/// let div = strings.intern("div");
/// assert_eq!(strings.intern("p"), div + 1);
/// assert_eq!(strings.intern("div"), div);
/// let table: Vec<String> = strings.into_strings();
/// assert_eq!(table, ["div", "p"]);
/// ```
#[derive(Clone, Debug, Default)]
pub struct StringTable {
    strings: Vec<String>,
    index: HashMap<String, u32>,
}

impl StringTable {
    pub fn new() -> StringTable {
        StringTable::default()
    }

    /// Start from an existing table (for example a decoded snapshot's). Later duplicates in
    /// `strings` keep their rows but `intern` returns the first.
    pub fn from_strings(strings: Vec<String>) -> StringTable {
        let mut index = HashMap::with_capacity(strings.len());
        for (i, s) in strings.iter().enumerate() {
            index.entry(s.clone()).or_insert(i as u32);
        }
        StringTable { strings, index }
    }

    /// The index of `s`, adding it if it is new.
    pub fn intern(&mut self, s: &str) -> u32 {
        if let Some(&i) = self.index.get(s) {
            return i;
        }
        let i = self.strings.len() as u32;
        self.strings.push(s.to_owned());
        self.index.insert(s.to_owned(), i);
        i
    }

    /// The strings interned so far, in index order.
    pub fn as_slice(&self) -> &[String] {
        &self.strings
    }

    pub fn len(&self) -> usize {
        self.strings.len()
    }

    pub fn is_empty(&self) -> bool {
        self.strings.is_empty()
    }

    /// The finished table, ready for [`Snapshot::strings`](crate::Snapshot::strings).
    pub fn into_strings(self) -> Vec<String> {
        self.strings
    }
}
