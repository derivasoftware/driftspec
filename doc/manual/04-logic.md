# Logic

The logical perspective says what must always hold. Structure and behaviour describe the
system; logic judges it. A rule is a sentence about the design that driftspec evaluates on
every check, and a state machine says in which order the operations of a class may be
called.

## A rule

A rule says what it speaks about (`for`), and what must hold for each of them (`holds`) or
must never happen (`never`). This one: no method of the store names a class of the web.

```ds
package shop {
  requirement REQ-00001-1: The store shall not depend on the web

  module web {
    class Page {
      + show() -> void
    }
  }

  module store {
    class Order {
      + total() -> int
    }

    rule store-knows-no-web {
      title: No class of the store uses the web
      @requirement REQ-00001-1
      for class c in shop@store
      never m in c, m uses x, x in shop@web
    }
  }
}

diagram CL_Shop {
  kind: class
  include: shop@*
}
```

The body is a list of literals joined by commas, all of which must hold at once. A literal is
a relation of the model (`m uses x`), a kind (`x is class`), containment (`x in shop@web`,
at any depth) or a comparison; a value compared is a number, a `"string"`, `true` or
`false`. A bare name is a variable; something of the design is written
with its whole identity. A variable that `for` does not bind means "some": `m in c, m uses x`
reads "some member of c uses some x".

A range may name several kinds at once, joined by `|`: `for function|method f in shop@store`
binds `f` to every function and every method of the store, so one rule says what would
otherwise be one rule per kind. A table's `for` takes them the same way.

A rule answers to a requirement with `@requirement`, as a class does: it is how the
requirement is made true in that box. A rule that answers to none is an open item of coverage.

## A rule that is broken

When the design breaks a rule, the finding names the rule and what breaks it. Here an order
has started to draw itself on a page.

```ds wrong
package shop {
  requirement REQ-00001-1: The store shall not depend on the web

  module web {
    class Page {
      + show() -> void
    }
  }

  module store {
    class Order {
      + total() -> int
      + draw(page: web::Page) -> void
    }

    rule store-knows-no-web {
      title: No class of the store uses the web
      @requirement REQ-00001-1
      for class c in shop@store
      never m in c, m uses x, x in shop@web
    }
  }
}

diagram CL_Shop {
  kind: class
  include: shop@*
}
```

A broken rule fails the check. A rule that only marks what is still pending is written with
`severity: warning` in its body: each breach is then `W-RULE-BROKEN`, told the same way, and
the check passes. A rule with no severity, or `severity: error`, is `E-RULE-BROKEN`.

## What a relation sees

Each relation starts from some kinds of entity and not from others, and a rule reads exactly
what the model records. A class relates to other classes through its members: an attribute
owns, refers to or shares what it holds (`owns`, `refs`, `shares`), and `uses` is a type that
a signature or a behaviour names. So the rule above does not see a store that keeps a page in
an attribute: `- refs page: web::Page` is a `refs`, and the rule still holds.

| Relation | From | To |
|---|---|---|
| `in` | anything | the box that holds it, at any depth; for a requirement, the package or module it is written in: one nested in a class or a method is what that class or method `satisfies` |
| `contains` | a box | what is declared directly in it, one level down: `m contains c` is a class of `m` itself and not of a module inside it; a requirement is contained by nothing, and is read with `in` or `satisfies` |
| `owns`, `refs`, `shares` | an attribute | the class or enum it holds |
| `uses` | a method, an operation, a sequence | a type its signature or its steps name |
| `inherits`, `realises` | a class | the class it derives from; the interface it carries out |
| `satisfies`, `constrained-by` | a piece of the design | the requirement it makes true; the constraint it obeys |
| `verifies`, `refines` | a verification; a requirement | what it verifies; the requirement it details |

`ds manual <kind>` lists every relation from and to that kind, and `ds query <workspace>
relations <id>` shows the ones an entity takes part in.

`in` and `contains` read the same boxes at two depths. This rule asks every module of `forge`
that holds modules to keep its classes in them: `never c in m, c is class` would also break for
`gitlab`, which only holds `Note` a level down, so it reads `contains`, the module's own classes:

```ds
package forge {
  requirement REQ-00001-1: An implementation shall keep its classes in its class modules

  module gitlab {
    module notes {
      class Note {
        + text() -> string
      }
    }
  }

  rule implementations-hold-no-classes {
    title: An implementation's classes are its class modules'
    @requirement REQ-00001-1
    for module m in forge
    where m contains n, n is module
    never m contains c, c is class
  }
}
```

## What a verdict says about the code

A rule judges the design as it is written, never the code. It holds for the code only as far
as something holds the code to the design. With argos, a tool that compares a design with the
code and with recorded test runs, that is:

- the classes, their members, their signatures and their bases, compared with the code;
- a call between subjects drawn in different diagrams, compared with the calls the recorded
  test runs made.

Nothing compares a C++ file's includes, a call that no test makes, or a call between two
subjects drawn in the same diagram. A rule about those is a rule about the design: a review
or a test of its own holds the code to it.

## Saying "depends" once: a definition

When the same idea appears in several rules, name it once. A definition is a relation made
of others, one `if` line per case in which it holds; any one case is enough. This one says
what depending is for this shop, through any member, and two rules use it.

```ds
package shop {
  requirement REQ-00001-1: The store shall not depend on the web

  definition depends(c, x) {
    title: c depends on x through one of its members
    if m in c, m uses x
    if m in c, m owns x
    if m in c, m refs x
    if m in c, m shares x
  }

  module web {
    class Page {
      + show() -> void
    }
  }

  module store {
    class Order {
      + total() -> int
    }
    class Basket {
      - refs order: Order
    }
  }

  rule store-knows-no-web {
    title: No class of the store depends on the web
    @requirement REQ-00001-1
    for class c in shop@store
    never depends(c, x), x in shop@web
  }

  rule web-knows-no-basket {
    title: No class of the web depends on the basket
    @requirement REQ-00001-1
    for class c in shop@web
    never depends(c, shop@store::Basket)
  }
}
```

A definition written in a package is seen by the rules of that package and of its modules. A
diagram is written outside every package, so a table names a package's definition by its
identity: `where shop@depends(c, x)`. It
may apply other definitions, and itself: a definition that reaches through a chain of `uses`
is written with one case for one step and one for one step more.

## When a rule speaks of nothing

A rule that names a relation, a kind, a box or a definition the design does not have would
hold forever and prove nothing, so it is a finding of its own: `E-RULE-UNKNOWN` for a name
nothing declares, and `W-RULE-NEVER-MATCHES` for a literal that can never be true. Here `use`
is not a relation; the relation is `uses`.

```ds wrong
package shop {
  requirement REQ-00001-1: The store shall not depend on the web

  module web {
    class Page {
      + show() -> void
    }
  }

  module store {
    class Order {
      + total() -> int
    }

    rule store-knows-no-web {
      title: No class of the store uses the web
      @requirement REQ-00001-1
      for class c in shop@store
      never m in c, m use x, x in shop@web
    }
  }
}
```

## Filtering and reading fields

`where` keeps only some of what `for` ranges over, and a comparison may read a field of what
a variable is bound to. This rule asks that every approved requirement be satisfied by something.

```ds
package shop {
  requirement REQ-00001-1 {
    title: The cart shall total the price of its lines
    status: approved
  }
  requirement REQ-00002-1 {
    title: The cart shall remember its customer
    status: draft
  }

  module store {
    class Cart {
      + total() -> int {
        @requirement REQ-00001-1
      }
    }
  }

  rule approved-are-kept {
    title: Every approved requirement is satisfied by something
    @requirement REQ-00001-1
    for requirement r in shop
    where r.status = "approved"
    holds x satisfies r
  }
}

diagram REQ_Shop {
  kind: requirement
  include: shop@*
}
```

A comparison of a field reads what its variable is bound to and never says what the variable is. Neither does a `not`.
So every variable they read must be named somewhere else: by `for`, or by a relation, a kind, a containment or a
definition, in the same part. The `never`, the `holds` and a table's columns can also use what the `where` named. The
`where` cannot use what they name. In the rule above, `for` names `r`.
A variable nothing names so is a finding (E-RULE-UNSAFE), and the rule or definition is not evaluated until it is fixed.
A table has the same rule for its columns and its `where`: it stays empty until it is fixed.

| Not this | Write this | Why |
|---|---|---|
| `where q.status = "draft"`, `never c satisfies q` | `never c satisfies q, q.status = "draft"` | `where` does not say what `q` is; the `never` does not say it for the `where` |
| `if r.status = "draft"` in `definition draft(r)` | `if r is requirement, r.status = "draft"` | nothing says what `r` is |
| `column y: y where y.name = "A"` in a table | `column y: y where y is class, y.name = "A"` | nothing says what `y` is |

The order within a part does not matter: `never q.status = "draft", c satisfies q` answers the same.

## What an entity is, and its name against a pattern

A rule reads what an entity is as a function of the variable bound to it: `name(x)` is its name as written,
`id(x)` its identity and `kind(x)` the name of its kind. They read what `x` is bound to and never bind it, and no
definition may take those names. The dot stays for a field the design writes, as `r.status`.

`matches` holds when a value contains a match of a pattern, written as a string in ECMAScript regular expression
syntax; `^` and `$` anchor it. Each pattern is compiled once, when its rule is checked, and a pattern that does not
compile is a finding at the rule (E-RULE-PATTERN). A member's flag reads as a kind does: `m is abstract`.

These rules ask that every interface be named I and a capital, and every class with an abstract member A and a
capital.

```ds
package shop {
  requirement REQ-00001-1 {
    title: The shop shall name its boxes by their role
  }

  module store {
    interface IPricing {
      operation price(item: string) -> int
    }
    class APricing {
      + abstract price(item: string) -> int
      + currency() -> string
    }
  }

  rule interfaces-are-named-i {
    title: An interface is named I and a capital
    @requirement REQ-00001-1
    for interface i in shop
    holds name(i) matches "^I[A-Z]"
  }

  rule abstract-classes-are-named-a {
    title: A class with an abstract member is named A and a capital
    @requirement REQ-00001-1
    for class c in shop
    where m in c, m is abstract
    holds name(c) matches "^A[A-Z]"
  }
}
```

## The types a signature names: has

A relation reaches only what the design declares: `o uses x` finds a class or an enum, never `dict` or `str`. Every
name a signature writes is still kept, declared or not, in its `types` field: an operation, a method, a function or
an operator lists each name of its parameters' types and of what it gives back, and an attribute each name of its
type, once each and in the order written. `links(id: str) -> list[dict]` has `types: str, list, dict`. A sequence
lists the names its locals' and participants' types write, a frame's locals among them, so `for sequence s` with
`never has(s.types, "dict")` asks that no behaviour hold a dict. A template parameter of the method or function it
is the behaviour of, `U` of `pick<U>`, is left out, as it is from that method's own `types`.

`has(x.f, v)` holds when the list field `f` of what `x` is bound to holds `v` among its names, each name compared
whole: `has(o.types, "dict")` holds for `list[dict]` and not for `Dictionary`. Like `matches`, it reads what a
positive literal binds and binds nothing, and no definition may take its name. A field some kind declares and none
declares a list, as `returns`, is a finding at the rule (E-RULE-UNKNOWN).

This rule asks that an interface give back values of the domain:

```ds
package iris {
  requirement REQ-00001-1: An interface shall give back values of the domain

  module forge {
    class Link {
      + url: string
    }
    interface ILinks {
      operation link(id: string) -> Link
    }
  }

  rule interfaces-give-back-the-domain {
    title: No operation of an interface gives back or takes a dict
    @requirement REQ-00001-1
    for operation o in iris
    never has(o.types, "dict")
  }
}
```

## The rules as a table

A table lists whatever a rule may range over. This one lists the rules of the shop: what each
says, the requirement it answers to, and whether the model satisfies it. `r.holds` in a column
is that verdict: `holds`, `broken`, or `not evaluated` for a rule that was not evaluated (it has an error, or not exactly one
claim) or that can never match (one of its conditions matches nothing). `r.never` is the text of a `never`. A table and its
columns are written as in the intent chapter, where a `where` on the same line as a column such as `x.id` belongs to that column, and one on the line under it filters the table.

```ds
package shop {
  requirement REQ-00001-1: The store shall not depend on the web

  module web {
    class Page {
      + show() -> void
    }
  }

  module store {
    class Order {
      + total() -> int
    }

    rule store-knows-no-web {
      title: No class of the store uses the web
      @requirement REQ-00001-1
      for class c in shop@store
      never m in c, m uses x, x in shop@web
    }

    rule store-refers-to-no-web {
      title: No attribute of the store refers to the web
      @requirement REQ-00001-1
      for attribute a in shop@store
      never a refs t, t in shop@web
    }
  }
}

diagram TB_Rules {
  kind: table
  for rule r in shop
  column rule: r.title
  column requirement: x where r satisfies x
  column model: r.holds
}
```

## A state machine

A state machine is the life of a class: the states it goes through and the operation that
takes it from one to the next.

```ds
package shop {
  module store {
    class Order {
      + pay() -> void
      + ship() -> void
      + cancel() -> void
    }

    state Order {
      initial Open
      final Shipped, Cancelled
      Open -> Paid on pay
      Paid -> Shipped on ship
      Open -> Cancelled on cancel
      Paid -> Cancelled on cancel
    }
  }
}

diagram ST_Order {
  kind: state
  include: shop@store::Order
}
```

`initial` says where the machine starts, and `final` the states it ends in. The drawing shows
the start as a filled dot with an arrow to the initial state, and each final state with an
arrow to a bullseye. A transition out of a final state is reported (W-STATE-LEAVES-FINAL): the
machine cannot both end there and go on. A state that nothing leaves is not taken as final; a
machine written in part says only what it says.

## The machine as a table

The same machine as a table: the operations down, the states across, and in each cell where
the operation takes the state. An empty cell is a pair the machine says nothing about.

```ds
package shop {
  module store {
    class Order {
      + pay() -> void
      + ship() -> void
      + cancel() -> void
    }

    state Order {
      initial Open
      Open -> Paid on pay
      Paid -> Shipped on ship
      Open -> Cancelled on cancel
      Paid -> Cancelled on cancel
    }
  }
}

diagram TB_Order {
  kind: table
  include: shop@store::Order
}
```

## The machine holds the behaviour

A state machine is checked against the sequences. A behaviour that calls an operation when
the machine does not allow it is a finding: here an order is shipped and then cancelled, and
nothing takes `Shipped` anywhere on `cancel`. The check follows the calls one sequence makes on
one attribute or local, in order, starting from any state the machine has; it does not assume
the machine starts at `initial`, and it does not carry a state into a call that has a sequence
of its own.

```ds wrong
package shop {
  module store {
    class Order {
      + pay() -> void
      + ship() -> void
      + cancel() -> void
    }

    state Order {
      initial Open
      Open -> Paid on pay
      Paid -> Shipped on ship
      Open -> Cancelled on cancel
      Paid -> Cancelled on cancel
    }

    class Desk {
      + send(order: Order) -> void
    }

    sequence Desk::send {
      self -> order.pay()
      self -> order.ship()
      self -> order.cancel()
    }
  }
}

diagram TB_Order {
  kind: table
  include: shop@store::Order
}
```
