;;; -*- lexical-binding: t -*-

(defconst ochre-mode-syntax-table
  (let ((st (make-syntax-table)))
    ;; Chars and strings both use double-quote syntax
    (modify-syntax-entry ?' "\"" st)
    (modify-syntax-entry ?\" "\"" st)
    ;; '#' starts a line comment; newline ends it
    (modify-syntax-entry ?# "<" st)
    (modify-syntax-entry ?\n ">" st)
    st))

(defconst ochre-keywords
  '("fun" "struct" "const" "import" "return" "creturn"))

(defconst ochre-funcs
  '("as" "new" "cast" "delete" "call0" "call1" "call2" "call3" "call4" "call5" "call6" "dump" "argv"))

(defconst ochre-builtin
  '("jmp" "cjmp"))

(defconst ochre-types
  '("i8" "i16" "i32" "i64" "u8" "u16" "u32" "u64"))

(defconst ochre-highlights
  `(("\\_<&[^[:space:]\n]+"                 . font-lock-variable-name-face)
    ("\\(?:^\\|\\s-\\)@[^[:space:]\n]+"     . font-lock-variable-name-face)
    ("\\^+\\w+"                             . font-lock-type-face)
    (,(regexp-opt ochre-types 'symbols)     . font-lock-type-face)
    (,(regexp-opt ochre-keywords 'symbols)  . font-lock-keyword-face)
    (,(regexp-opt ochre-funcs 'symbols)     . font-lock-function-name-face)
    (,(regexp-opt ochre-builtin 'symbols)   . font-lock-builtin-face)
    ("-?\\<-?[0-9]+\\(\\.[0-9]+\\)?\\>"     . font-lock-constant-face)
    ("\\_<\\([a-zA-Z_][a-zA-Z0-9_]*\\):"    . font-lock-keyword-face)))

(define-derived-mode ochre-mode prog-mode "Ochre"
  "Major Mode for editing Ochre source code."
  :syntax-table ochre-mode-syntax-table
  (setq-local comment-start "# ")
  (setq-local comment-end "")
  (setq font-lock-defaults '(ochre-highlights)))

(add-to-list 'auto-mode-alist '("\\.och\\'" . ochre-mode))
