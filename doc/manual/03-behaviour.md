# Behaviour

The functional perspective says what happens. It stands on the structure: a behaviour is
always the behaviour of something already declared (a method, a function, an operation of
an interface), and every message it sends has to be one the receiver offers.

## A sequence

A sequence tells one operation step by step. `self -> stock.has(item) -> ok` reads: I ask
my `stock` for `has(item)` and call the answer `ok`.

```ds
package shop {
  module store {
    class Stock {
      + has(item: std::string) -> bool
    }

    class Cart {
      - stock: Stock
      + add(item: std::string) -> bool
    }

    sequence Cart::add {
      self -> stock.has(item) -> ok
      return ok
    }
  }
}

diagram SEQ_Add {
  kind: sequence
  include: shop@store::Cart::add
}
```

## Messages are checked

A message is held to the classes. One sent to an operation the receiver does not have is a
finding, at the line where it is written.

```ds wrong
package shop {
  module store {
    class Stock {
      + has(item: std::string) -> bool
    }

    class Cart {
      - stock: Stock
      + add(item: std::string) -> bool
    }

    sequence Cart::add {
      self -> stock.reserve(item) -> ok
      return ok
    }
  }
}

diagram SEQ_Add {
  kind: sequence
  include: shop@store::Cart::add
}
```

## Branches and loops

`opt` is a step that may happen, `alt` chooses between branches, `loop` repeats. What decides is
written as plain words after the keyword.

```ds
package shop {
  module store {
    class Line {
      + subtotal() -> int
    }

    class Cart {
      - owns many lines: std::vector<Line>
      + total() -> int
    }

    sequence Cart::total {
      local line: Line
      loop each line {
        self -> line.subtotal() -> part
      }
      return sum
    }
  }
}

diagram SEQ_Total {
  kind: sequence
  include: shop@store::Cart::total
}
```

`alt` takes an `else`, the branch taken when what decides does not hold. To choose among more than
two, write `else if`, as many times as you need, with the plain `else` last. It is drawn as one
frame with a line between the branches. Each branch may name a scenario: `else if <prose> / <name>`.

```ds
package config {
  module reader {
    function parse(line: std::string) -> int
    - function section(line: std::string) -> int
    - function pair(line: std::string) -> int

    sequence parse {
      alt the line is a comment {
        return 0
      } else if the line opens a section {
        -> section(line) -> code
      } else {
        -> pair(line) -> code
      }
      return code
    }
  }
}

diagram SEQ_Parse {
  kind: sequence
  include: config@reader::parse
}
```

`else if` means exactly an `alt` written inside the `else`. That form is valid too. It is drawn as
one frame inside another: the `else` line of the outer one sits above the inner frame.

```ds
package config {
  module reader {
    function parse(line: std::string) -> int
    - function section(line: std::string) -> int
    - function pair(line: std::string) -> int

    sequence parse {
      alt the line is a comment {
        return 0
      } else {
        alt the line opens a section {
          -> section(line) -> code
        } else {
          -> pair(line) -> code
        }
      }
      return code
    }
  }
}

diagram SEQ_Parse {
  kind: sequence
  include: config@reader::parse
}
```

`group` names a stretch of steps in plain words, such as the steps that set something up. It is no
choice: it takes no `else` and names no scenario, and every path runs its steps. It is drawn as a
frame with its words as the label.

```ds
package config {
  module reader {
    function load(path: std::string) -> int
    - function open(path: std::string) -> int
    - function parse(line: std::string) -> int

    sequence load {
      group entry: the file is read {
        -> open(path) -> file
        -> parse(file) -> code
      }
      return code
    }
  }
}

diagram SEQ_Load {
  kind: sequence
  include: config@reader::load
}
```

## Scenarios

A branch may carry a name after a slash, and that name is a scenario: one way the operation
can go. A diagram can ask for the whole behaviour or for one scenario alone.

```ds
package shop {
  module store {
    class Stock {
      + has(item: std::string) -> bool
      + reserve(item: std::string) -> void
    }

    class Cart {
      - stock: Stock
      + add(item: std::string) -> bool
    }

    sequence Cart::add {
      self -> stock.has(item) -> ok
      opt the item is out of stock / sold-out {
        return false
      }
      self -> stock.reserve(item)
      return true
    }
  }
}

diagram SEQ_Add {
  kind: sequence
  include: shop@store::Cart::add
}

diagram SEQ_SoldOut {
  kind: sequence
  include: shop@store::Cart::add / sold-out
}
```

## One call inside another

When a sequence calls an operation that has a sequence of its own, the diagram can follow it.
`depth:` says how far: `0`, or no `depth:`, follows no call, `1` goes one level down and `*` goes all the way down.
Each call it expands is
drawn with its callee's body in a frame that names it, `call Cart::total`, so where the body starts and ends is
drawn, the frames inside it included.

```ds
package shop {
  module store {
    class Card {
      + pay(amount: int) -> bool
    }

    class Line {
      + subtotal() -> int
    }

    class Cart {
      - owns many lines: std::vector<Line>
      + total() -> int
      + checkout(card: Card) -> bool
    }

    sequence Cart::total {
      local line: Line
      loop each line {
        self -> line.subtotal() -> part
      }
      return sum
    }

    sequence Cart::checkout {
      -> total() -> amount
      self -> card.pay(amount) -> paid
      return paid
    }
  }
}

diagram SEQ_Checkout {
  kind: sequence
  include: shop@store::Cart::checkout
  depth: *
}
```

## Who calls whom: a calls diagram

A design made of functions reads by its calls. `kind: calls` draws a box for each function its
`include:` takes, inside the box of its module, and an arrow from each caller to each function it
calls, callers above callees. It needs nothing written but the behaviours: the calls are the ones
the sequences write, in every scenario.

```ds
package config {
  module reader {
    function load(path: std::string, handler: Handler) -> int
    function parse(text: std::string, handler: Handler) -> int
    - function trim(line: std::string) -> std::string

    class Handler {
      + abstract call(name: std::string, value: std::string) -> int
    }

    sequence load {
      -> read_file(path) -> text
      -> parse(text, handler) -> error
      return error
    }

    sequence parse {
      loop each line {
        -> trim(line) -> line
        self -> handler.call(name, value) -> ok
      }
      return 0
    }
  }
}

diagram CALLS_reader {
  kind: calls
  include: config@reader::*
}
```

`load` calls `parse`, and `parse` calls `trim`. `handler.call` is made through a parameter: it is
drawn dashed, to the contract the call reaches (`Handler`), and labelled with the parameter.
`read_file` is declared nowhere in the design, so it is no box: `load`'s box lists it. A declared
function that is passed as an argument, to be called through a parameter, is not called where it
is passed, but it is used there: a dashed arrow from the caller that passes it says as what
(`passes as handler`). A box shows
the function's name; its signature is what it says when pointed at, and a private function says so.

## A behaviour's calls by depth: a call tree

`kind: calltree` follows one behaviour down: a box for each call its sequence writes, then for each
call of what it calls, in rows by depth and in the order written. `depth:` says how deep: `*` for
every level, and one level when it is not written (a sequence diagram follows none).

```ds
package walk {
  module tree {
    function visit(path: std::string) -> int
    function scan(path: std::string) -> int
    function load(path: std::string) -> int
    function main(path: std::string) -> int

    sequence visit {
      loop each entry of the folder {
        alt the entry is a folder / folder {
          -> visit(entry) -> code
        } else / file {
          -> load(entry) -> code
        }
      }
      return 0
    }

    sequence load {
      opt the file does not open / unreadable {
        fail Unreadable
      }
      opt the file is empty / empty {
        return 2
      }
      return 0
    }

    sequence scan {
      -> load(path) -> code
      return code
    }

    sequence main {
      attempt {
        -> visit(path) -> code
      } on Unreadable / unreadable {
        return 1
      }
      -> scan(path) -> code
      return code
    }
  }
}

diagram CALLTREE_main {
  kind: calltree
  include: walk@tree::main
  depth: *
}
```

Each box says where its call sits in its caller, on the first line under its name: `⟳` when it is in a loop,
which the caller's box names once, and the branch or scenario around it (`at ⟳ [folder]`,
`at ⟳ [file]`). The arrows carry no text, so the calls leaving one box never crowd each other. `visit` calls itself, so the second
`visit` ends the path, marked as recursion.

The boxes also say how the behaviour can end early. An exit starts where a scenario returns or
fails (`✖ unreadable → fails Unreadable` in `load`). It passes up (`↑`) through a caller that returns
what it got from the call, and a fail through any caller that does not handle it in an `attempt`:
`scan` returns `load`'s code, so `empty → return 2` reaches `main`, while `visit` returns `0`, so it
stops there. `main` handles `Unreadable` around `visit`, but not around `scan`, so it still reaches
`main` through `scan`.

## Every way to reach a function: a callers diagram

`kind: callers` starts from a function and goes up: what calls it, what calls those, up to the
entry points, the public functions nothing in the design calls.

```ds
package walk {
  module tree {
    function main(path: std::string) -> int
    function visit(path: std::string) -> int
    - function load(path: std::string) -> int

    sequence main {
      -> visit(path) -> code
      return code
    }

    sequence visit {
      loop each entry of the folder {
        alt the entry is a folder / folder {
          -> visit(entry) -> code
        } else / file {
          -> load(entry) -> code
        }
      }
      return 0
    }
  }
}

diagram CALLERS_load {
  kind: callers
  include: walk@tree::load
}

diagram STACKS_load {
  kind: callers
  include: walk@tree::load
  show: stacks
}
```

`CALLERS_load` is an inverted tree: `load` at the bottom, one box per function above it, and an
arrow from each caller with every place the call sits (`⟳ [file]`). `main` is marked as the entry;
a public function in between is marked public, since a user of the design may call it too.

`STACKS_load` draws the same reach one way at a time, as a debugger's backtrace: a column per way,
`#0 load` at the top and the entry at the bottom, each frame saying where its call sits. `visit`
calls itself, so one way turns back on itself: it ends at the second `visit`, marked. Past 24
ways, the rest are counted below the drawing instead of drawn.

A function that is never called by name but handed in as an argument, to be called through a
parameter, is reached through the call made through that parameter, and only on the way that
hands it in: a stack of it goes up through the caller that passed it, not through every caller.

## The marks of the call diagrams

What the calls diagram, the call tree and the callers diagram write on their boxes and arrows:

| Mark | Where | What it says |
|---|---|---|
| `«private»` | a function's box | it is private (`-`): only its own module calls it |
| `«not in the design»` | a call tree's box | the design declares nothing by this name: `fopen()` |
| `«through handler»` | a call tree's box | the call is made through the parameter `handler`; its title names the contract it reaches |
| dashed arrow `handler` | calls diagram | a call through the parameter `handler`, to the contract it reaches |
| dashed arrow `passes as reader` | calls diagram | the caller passes this function as the argument `reader`: it uses it without calling it |
| `calls fopen, fclose` | calls diagram, a caller's box | what it calls that the design does not declare |
| `⟳ each line` | a call tree's box | the loop its calls sit in, named once |
| `at ⟳ [pair]` | a call tree's box | where its call sits in its caller: in the loop, in the branch or scenario `pair` |
| `✖ open-failed → return -1` | a call tree's box | an exit that starts in this call: the scenario it ends and what it returns or fails with |
| `↑ read-failed → return -3 (from ini_parse_file)` | a call tree's box | an exit of a callee that passes up through this call, and where it starts |
| `«↺ recursion»`, `↺`, `«↺ already in the stack»`, `↺ back to …` | a call tree's box, a callers diagram's arrow, a stack's last frame and its heading | the call goes back to a function already on the path: the path ends there |
| `«target»` | a callers diagram's box | the function asked about |
| `«entry»` | a callers diagram's box | a public function nothing in the design calls: where a way to the target starts |
| `«public»` | a callers diagram's box | a public function something in the design calls: a way may start here too |
| `#0` … `#3`, `calls #0 …` | a stack of `show: stacks` | the frames of one way, the target first; each frame says where its call to the one above sits |
| `handed in by …` | a callers diagram's arrow | the function is reached through a parameter only on the way that hands it in |

## Failures

An operation says what it may fail with (`fails SoldOut`). A sequence ends a path with
`fail`, and whoever calls it handles the failure with `attempt … on`.

What a signature promises depends on how it is written. A method with no `fails` promises
nothing, and nothing is checked; `fails nothing`, or a list, is a promise, and a failure that
escapes it is a finding (`W-FAILURE-UNDECLARED`). An operation of an interface is a boundary,
so it always says what escapes it.

```ds
package shop {
  module store {
    class Stock {
      + reserve(item: std::string) -> void fails SoldOut
    }

    class Cart {
      - stock: Stock
      + add(item: std::string) -> bool
    }

    sequence Stock::reserve {
      opt nothing is left / empty {
        fail SoldOut
      }
    }

    sequence Cart::add {
      attempt {
        self -> stock.reserve(item)
      } on SoldOut {
        return false
      }
      return true
    }
  }
}

diagram SEQ_Add {
  kind: sequence
  include: shop@store::Cart::add
  depth: *
}
```

## The behaviour of an interface

An operation of an interface has a sequence too: what the package does when it is asked from
outside. Here the command line builds a cart and charges it.

```ds
package shop {
  interface shell {
    kind: cli
    operation buy(item: string) -> int {
      command: shop buy <item>
      exit 0: default
    }
  }

  sequence shell::buy {
    local cart: store::Cart
    local card: store::Card
    self -> cart.checkout(card) -> paid
    return 0
  }

  module store {
    class Card {
      + pay(amount: int) -> bool
    }

    class Cart {
      + checkout(card: Card) -> bool
    }

    sequence Cart::checkout {
      self -> card.pay(amount) -> paid
      return paid
    }
  }
}

diagram SEQ_Buy {
  kind: sequence
  include: shop@shell::buy
  depth: *
}
```

## Carrying out a use case

A use case is carried out by an operation of an interface that names it after its signature.
Each outcome of the use case is a scenario of that operation with the same name, and a command
line says which exit code ends each one. An outcome with no scenario is an open item of
coverage, and so is a use case that no operation carries out.

```ds
package shop {
  requirement SREQ-00001-1: The shop shall sell an item from the command line

  usecase UC-00001-1 buy(item: string) -> int {
    title: Buy an item
    status: draft
    @requirement SREQ-00001-1
    outcome default: the number of the order
    outcome sold-out: the item is not in stock
  }

  interface shell {
    kind: cli
    operation buy(item: string) -> int : UC-00001-1 {
      command: shop buy <item>
      exit 0: default
      exit 3: sold-out
    }
  }

  sequence shell::buy {
    local cart: store::Cart
    self -> cart.add(item) -> added
    alt the item is in stock {
      return 0
    } else / sold-out {
      return 3
    }
  }

  module store {
    class Cart {
      + add(item: std::string) -> bool
    }
  }
}

diagram SEQ_SoldOut {
  kind: sequence
  include: shop@shell::buy / sold-out
}
```

## The story of a requirement

A sequence whose subject is a requirement tells its story: what happens, between the boxes of the
design, when the test that verifies it runs. It is told from outside, so it has no `self`. Each
message names who sends it: the test, or the box that calls. One that names nobody is
`E-STORY-NO-SENDER`.

A message to a box names what it calls by its path inside the box: a function of a module in it,
or a method of a class in it. The call is bound to that function or method, and checked against it,
as any call is. A local is typed by the workspace's name for its type. A story promises no failure
of its own, and its evidence is the requirement's verifications.

```ds
package shop {
  requirement REQ-00001-1 {
    title: A sale shall take the item from the warehouse
  }

  package warehouse {
    module stock {
      function take(item: str) -> int
      class Shelf {
        + count() -> int
      }
    }
  }

  package sales {
    module desk {
      function sell(item: str) -> int
    }
  }

  sequence REQ-00001-1 {
    test -> sales.desk::sell(item)
    sales -> warehouse.stock::take(item)
    sales -> warehouse.stock::Shelf::count()
  }
}

diagram SEQ_Sale {
  kind: sequence
  include: REQ-00001-1
  close: package
}
```

### A ref

A story may stand, closed, for another one: `ref` names the requirement whose story it is, a scenario
of it if one is meant, and the lifelines it stands over. It holds no step. The diagram draws it as a box
over those lifelines, on a row of its own between the messages round it, and inside any frame round it.
Each lifeline it names is a box, a name of the story's context, or a name its messages write, as `test`.
A story nobody tells, or a name the story neither knows nor writes, is `E-REF-UNKNOWN`.

```ds
package shop {
  requirement REQ-00001-1 {
    title: A sale shall take the item from the warehouse
  }
  requirement REQ-00002-1 {
    title: A sale shall be paid
  }

  package warehouse {
    module stock {
      function take(item: str) -> int
    }
  }

  package sales {
    module desk {
      function sell(item: str) -> int
      function pay(amount: int) -> int
    }
  }

  sequence REQ-00001-1 {
    test -> sales.desk::sell(item)
    sales -> warehouse.stock::take(item)
  }

  sequence REQ-00002-1 {
    test -> sales.desk::sell(item)
    ref REQ-00001-1 over sales, warehouse
    test -> sales.desk::pay(amount)
  }
}

diagram SEQ_Paid {
  kind: sequence
  include: REQ-00002-1
  close: package
}
```

## Outcomes, scenarios, failures and exit codes

The same way through a behaviour has a name in each place that tells it:

| Where | Written | It is |
|---|---|---|
| a use case | `outcome sold-out: …` | an end the use case may come to |
| the operation that carries it out | `/ sold-out` on a branch, or `sequence shell::buy / sold-out` | the scenario of the same name |
| a command line | `exit 3: sold-out` | the exit code that ends that scenario |
| a path that fails | `fail SoldOut` | the end of that path, in that failure; whoever calls handles it with `attempt … on` |

`default` is the path that takes no named branch: the outcome `default`, the scenario a call follows
when it names none, and `exit 0: default`. The default path does not fail. A diagram that expands
a call naming no scenario (`depth:`) still draws the callee whole, every branch in its frame.

## A tour

A tour plays a behaviour over the boxes it crosses: the map on one side, the sequence on the
other, and each message lit in both. In the playground it has a play button.

```ds
package shop {
  interface shell {
    kind: cli
    operation buy(item: string) -> int {
      command: shop buy <item>
      exit 0: default
    }
  }

  sequence shell::buy {
    local cart: store::Cart
    local card: store::Card
    self -> cart.checkout(card) -> paid
    return 0
  }

  module store {
    class Card {
      + pay(amount: int) -> bool
    }

    class Cart {
      + checkout(card: Card) -> bool
    }

    sequence Cart::checkout {
      self -> card.pay(amount) -> paid
      return paid
    }
  }
}

diagram TOUR_Buy {
  kind: tour
  include: shop@shell::buy
  depth: *
}
```

With no cut, as here, the tour follows the calls the way a sequence does. With a cut (`close: module`,
`close: package`) it stays in its own box: a call into another closed box is drawn, and says what it
expands to, but it is not followed. What that box does inside belongs to a tour of its own. `depth:`
then counts only the calls inside the box. An `unfold:` that names a call opens it, so that call is
followed past the edge.
