#include "drift/ds/app/CommandLine.hpp"

#include <CLI/CLI.hpp>
#include <algorithm>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "drift/core/emit/NotImplemented.hpp"

namespace drift {
namespace ds {
namespace app {

CommandLine::CommandLine() : manual_(metamodel_), commands_(metamodel_, look_) {}

int CommandLine::run(const std::vector<std::string>& argv) const {
  try {
    return execute(argv);
  } catch (const drift::core::emit::NotImplemented& e) {
    // a document asked in a technology ds does not write it in: bad usage, as a wrong command line is (DS-398)
    std::cerr << "ds: " << e.what() << "\n";
    return 2;
  } catch (const service::BadRequest& e) {
    // a request its use case cannot take: what the command line gave it is wrong, bad usage too (DS-407)
    std::cerr << "ds: " << e.what() << "\n";
    return 2;
  } catch (const std::exception& e) {
    // a file that cannot be read, or anything else the input makes impossible: said, with the code of bad input, never
    // an abort (DS-279)
    std::cerr << "ds: " << e.what() << "\n";
    return 2;
  }
}

int CommandLine::execute(const std::vector<std::string>& argv) const {
  CLI::App app{"ds: a software design as text, checked, drawn and asked", "ds"};
  app.set_version_flag("--version", "ds " + metamodel_.version());
  app.require_subcommand(1);
  app.footer("A workspace is a directory of .ds files read as one. Each command takes --help; ds manual tells the rest.");
  // each verb declares itself on its subcommand, and every one says its exit codes, from the one table the manual
  // prints too (DS-79)
  std::vector<std::pair<CLI::App*, std::unique_ptr<ICommand>>> verbs;
  for (const auto& name : CommandFactory::names()) {
    std::unique_ptr<ICommand> command = commands_.of(name);
    CLI::App* sub = app.add_subcommand(command->name(), command->summary());
    command->declare(*sub);
    if (const model::CommandSpec* spec = manual_.commandOf(command->name())) {
      std::string exits = "Exit codes:";
      for (const auto& e : spec->exits) exits += "\n  " + std::to_string(e.first) + "  " + e.second;
      sub->footer(exits);
    }
    verbs.emplace_back(sub, std::move(command));
  }
  // CLI11 takes the words after the program's name, last first, as it reads a C command line itself
  std::vector<std::string> words(argv.rbegin(), argv.rend());
  if (!words.empty()) words.pop_back();
  // a first word that is no option and no command is said so, with the commands: CLI11 says only "A subcommand is
  // required" (DS-859, LANG-06)
  if (!words.empty() && !words.back().empty() && words.back()[0] != '-') {
    const std::vector<std::string> names = CommandFactory::names();
    if (std::find(names.begin(), names.end(), words.back()) == names.end()) {
      std::string list;
      for (const auto& n : names) list += (list.empty() ? "" : ", ") + n;
      std::cerr << "ds: " << words.back() << " is not a command; the commands are " << list << "\n";
      return 2;
    }
  }
  try {
    app.parse(std::move(words));
  } catch (const CLI::ParseError& e) {
    const int code = app.exit(e);
    return code == 0 ? 0 : 2;  // help is not a failure; a wrong command line is bad usage
  }
  for (auto& [sub, command] : verbs) {
    if (!sub->parsed()) continue;
    const service::Outcome outcome = command->run();
    if (!outcome.message.empty()) std::cerr << outcome.message << "\n";  // why it did not end well, as ds has said it
    ran_ = std::move(command);  // kept, with the model it opened, as long as the command line (DS-1231)
    return exitOf(outcome);
  }
  return 2;  // CLI11 requires one verb: a parse that names none was said above
}

int CommandLine::exitOf(const service::Outcome& outcome) {
  // the exit table of design/ds/cli.ds: 0 when it went well, 1 for an end of the use case, 2 for bad usage
  static const std::map<std::string, int> codes = {
      {"default", 0},   {"errors", 1},     {"no-diagram", 1}, {"unknown-question", 1}, {"no-topic", 1},
      {"unwritten", 1}, {"no-history", 1}, {"bad-usage", 2},  {"no-workspace", 2},
  };
  const auto code = codes.find(outcome.name);
  return code == codes.end() ? 2 : code->second;
}

}  // namespace app
}  // namespace ds
}  // namespace drift
