# Syntax

<!-- made by tools/syntax.py from grammar/src/grammar.json; do not edit: run tools/syntax.py after the grammar changes -->

What may be written in a `.ds` file, rule by rule: the grammar ds parses with, as productions. A guide
(`ds manual structure`, `behaviour`, ...) says what each thing means and shows it in use; a kind's page
(`ds manual class`) its fields and an example. This page says only what is well formed, and all of it.

How to read it (W3C EBNF):

- `a ::= ...` defines `a`. A name in a production is another production; `"text"` is written as is.
- `x?` is optional, `x*` repeats zero or more times, `x+` one or more; `a | b` is either; `( )` groups.
- `/.../` is a token written as a regular expression; `/* ... */` under it says the same in words.
- Between any two tokens there may be spaces, tabs, newlines and `// comments`: none of them is shown.
- A word in quotes is a keyword only where a production writes it: elsewhere it is an ordinary name
  (`+ abstract: bool` is an attribute called `abstract`, BOK-00004-1).

Two tokens are read by the scanner, not by a production:

- `block_text`: the lines after `key:` on its own line, indented deeper than the key: a field's longer value.
- `type`: a type as the code writes it: brackets <> [] () nest; at the top level it ends at , ) ] > = { } a newline, a lone `:`, `->`, `<<`, `//` or the word `fails`.

## A file, its packages and modules

What a file holds at the top, and what a package, a module and a deployment take.

```
source_file ::= (package | diagram | style)*
package ::= visibility? "package" package_prefix* name "{" package_item* "}"
package_item ::= field
               | annotation
               | requirement
               | constraint
               | verification
               | usecase
               | rule
               | definition
               | interface
               | package
               | module
               | deployment
               | sequence
               | state
module ::= visibility? "module" name "{" module_item* "}"
deployment ::= "deployment" name "{" (field | annotation | module | deployment)* "}"
module_item ::= field
              | annotation
              | requirement
              | constraint
              | verification
              | usecase
              | rule
              | definition
              | interface
              | module
              | class
              | enum
              | function
              | attribute
              | sequence
              | state
```

## Artefacts

Requirements, verifications, constraints and use cases, with their outcomes.

```
requirement ::= "requirement" name ":" line_text
              | "requirement" name "{" (field | annotation | requirement | verification | constraint)* "}"
verification ::= "verification" name "{" (field | annotation)* "}"
constraint ::= "constraint" name ":" line_text | "constraint" name "{" (field | annotation)* "}"
usecase ::= "usecase" name (name parameters ("->" type)?)? (":" qualified_name)? "{" (field | annotation | outcome)* "}"
outcome ::= "outcome" name ("->" type)? ("fails" qualified_name)? ":" line_text
```

## Interfaces

An external interface and its operations.

```
interface ::= "interface" name "{" (field | annotation | operation)* "}"
operation ::= "operation" name parameters ("->" type)? fails? (":" qualified_name)? ("{" (field | annotation)* "}")?
```

## Classes, enums and functions

The low-level structure: a class and its members, an enum, a free function.

```
class ::= visibility? ("class" | "dataclass") name template_params? (":" type ("," type)*)? operator_set? class_body?
template_params ::= "<" template_param ("," template_param)* ">"
template_param ::= name (":" qualified_name)?
operator_set ::= "<<" operator_item ("," operator_item)* ">>"
operator_item ::= operator_symbol | name
operator_symbol ::= "=="
                  | "!="
                  | "+"
                  | "-"
                  | "*"
                  | "/"
                  | "%"
                  | "[]"
                  | "()"
                  | "++"
                  | "--"
                  | "!"
                  | "&&"
                  | "||"
                  | "&"
                  | "|"
                  | "^"
                  | "~"
                  | "="
class_body ::= "{" (field | annotation | method | attribute | operator | requirement | constraint | rule | definition)* "}"
method ::= visibility method_modifier* member_name template_params? parameters ("->" type)? fails? member_body?
method_modifier ::= "abstract" | "static" | "const"
attribute ::= visibility (ownership | "many" | "optional")* member_name ":" type ("=" default_value)? member_body?
ownership ::= "owns" | "refs" | "shares"
member_name ::= name
              | "abstract" | "static" | "const" | "owns" | "refs" | "shares" | "many" | "optional" | "function"
              | "~" /[A-Za-z_][A-Za-z0-9_]*(-[A-Za-z0-9_]+)*/
operator ::= "operator" operator_symbol parameters ("->" type)? member_body?
member_body ::= "{" (field | annotation | rule | requirement | constraint)* "}"
visibility ::= "+" | "-" | "#"
parameters ::= "(" (parameter ("," parameter)*)? ")"
parameter ::= (name | starred_name) (":" type)? ("=" default_value)?
starred_name ::= ("*" | "**") /[A-Za-z_][A-Za-z0-9_]*(-[A-Za-z0-9_]+)*/
default_value ::= number | string | "true" | "false" | qualified_name
guard ::= "[" guard_body "]"
guard_body ::= /[^\]\n]+/
    /* the text of a guard, up to its `]`, on one line */
enum ::= visibility? "enum" name "{" (field | annotation)* (enum_value ("," enum_value)* ","?)? "}"
enum_value ::= name ("=" number)?
function ::= visibility? "function" member_name template_params? parameters ("->" type)? fails? member_body?
fails ::= "fails" failures
failures ::= qualified_name ("," qualified_name)*
```

## Sequences

Behaviour as messages in order, and the frames around them.

```
sequence ::= "sequence" qualified_name overload_types? ("/" name)? "{" sequence_item* "}"
overload_types ::= "(" (type ("," type)*)? ")"
sequence_item ::= field
                | annotation
                | participant
                | local
                | message
                | return
                | fail
                | loop
                | alt
                | opt
                | attempt
                | group
                | ref
participant ::= "participant" name ":" type
local ::= "local" name ":" type
message ::= name? "->" (name ".")? qualified_name arguments ("/" name)? ("->" name)?
return ::= "return" (name | number | string | "true" | "false")?
fail ::= "fail" qualified_name
arguments ::= "(" (argument ("," argument)*)? ")"
argument ::= name ("." name)* | number | string
loop ::= "loop" condition branch_name? "{" sequence_item* "}"
alt ::= "alt" condition branch_name? "{" sequence_item* "}" else_if* ("else" ("/" name)? "{" sequence_item* "}")?
else_if ::= "else" "if" condition branch_name? "{" sequence_item* "}"
opt ::= "opt" condition branch_name? "{" sequence_item* "}"
branch_name ::= "/" name
group ::= "group" condition "{" sequence_item* "}"
ref ::= "ref" qualified_name ("/" name)? "over" name ("," name)*
attempt ::= "attempt" "{" sequence_item* "}" handler+
handler ::= "on" qualified_name branch_name? "{" sequence_item* "}"
condition ::= /([^{\/\n]|\/[^\s{\/])+/
    /* the text of a condition, up to its `{` or a `//` comment, on one line */
```

## State machines

A class's states and transitions, or an interface's navigation.

```
state ::= "state" qualified_name "{" (field | annotation | initial | final | view | transition | state_rule)* "}"
state_rule ::= name "if" state_literal ("," state_literal)*
state_literal ::= "not"? name (("=" | "!=") (name | number | "true" | "false"))?
view ::= "view" name "{" (field | annotation)* "}"
initial ::= "initial" name
final ::= "final" name ("," name)*
transition ::= name "->" name "on" name guard? ("/" name)?
```

## Rules and definitions

Statements over the model, and the relations derived from others.

```
rule ::= "rule" name "{" (field | annotation | rule_for | rule_where | rule_holds | rule_never)* "}"
rule_for ::= "for" range ("," range)*
range ::= kind_word ("|" kind_word)* name ("in" qualified_name)?
rule_where ::= "where" literals
rule_holds ::= "holds" literals
rule_never ::= "never" literals
definition ::= "definition" name "(" name ("," name)* ")" "{" (field | annotation | definition_case)* "}"
definition_case ::= "if" literals
literals ::= literal ("," literal)*
literal ::= "not"? (relation_atom | kind_atom | in_atom | compare_atom | call_atom | arg_atom | has_atom)
relation_atom ::= qualified_name relation_word qualified_name
relation_word ::= name | "owns" | "refs" | "shares" | "on"
kind_atom ::= qualified_name "is" kind_word
in_atom ::= qualified_name "in" qualified_name
compare_atom ::= term ("=" | "!=" | "<" | "<=" | ">" | ">=" | "matches") term
term ::= property_term | field_term | boolean | qualified_name | number | string
boolean ::= "true" | "false"
property_term ::= ("name" | "id" | "kind") "(" name ")"
field_term ::= name "." name
arg_atom ::= "arg" "(" qualified_name "," name "," term ")"
call_atom ::= qualified_name "(" qualified_name ("," qualified_name)* ")"
has_atom ::= "has" "(" field_term "," term ")"
kind_word ::= name
            | "package" | "module" | "class" | "interface" | "enum" | "function" | "requirement" | "verification" | "constraint" | "usecase" | "rule" | "definition" | "sequence" | "state" | "operation" | "diagram" | "outcome" | "view" | "operator" | "deployment"
```

## Diagrams and walkthroughs

The views asked of the model, a walkthrough's steps and a table's columns.

```
diagram ::= "diagram" name "{" (field | rule_for | rule_where | column | walk_step)* "}"
walk_step ::= "step" condition "{" field* "}"
column ::= "column" name ":" (column_field | property_term | column_related | column_holds)
column_field ::= name "." name
column_related ::= name "where" literals
column_holds ::= "holds" literals
```

## Style blocks

The presentation layer's rules of a design, at the top of a file: taken whole, read by driftcore (DS-1336).

```
style ::= "style" style_body
style_body ::= "{" /[^}]*/ "}"
```

## Annotations, fields and names

What every body shares: an annotation, a field, a name, a number.

```
annotation ::= "@" name spec_prefix? qualified_name
field ::= name number? ":" (block_text | line_text)?
line_text ::= /(\/[^ \t\r\n\f\v\/]\/*|\/[ \t\r\f\v]|[^ \t\r\n\f\v\/]\/*|[ \t\r\f\v])+/
    /* the rest of the line, up to a `//` comment: a field's value, with no quotes and no escapes */
qualified_name ::= package_prefix* name ("::" (name | "*"))*
package_prefix ::= /[A-Za-z_][A-Za-z0-9_]*(-[A-Za-z0-9_]+)*/ "@"
spec_prefix ::= /[A-Za-z_][A-Za-z0-9_]*(-[A-Za-z0-9_]+)*/ ":"
number ::= /-?[0-9]+(\.[0-9]+)?/
    /* an integer or a decimal, negative with `-` */
string ::= /"[^"\n]*"/
    /* text between double quotes, on one line */
name ::= /[A-Za-z_][A-Za-z0-9_]*(-[A-Za-z0-9_]+)*/
    /* a letter or `_`, then letters, digits and `_`; parts joined by `-` (REQ-00001-1, sort-by) */
comment ::= "//" /[^\n]*/
    /* `//` and the rest of the line */
```
