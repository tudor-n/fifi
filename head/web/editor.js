// The map editor: a stub for now. Classic script, used by page.html.
// Editor.open(map, {sh, names, learned, moving, onSave, onClose}): map = a MapDef map, or null for a new one.
const Editor = {
  open(map, { sh, names, learned, moving, onSave, onClose }) {},
  close() {},
  changed: () => false,
  leave() {},          // the user wants out
};
