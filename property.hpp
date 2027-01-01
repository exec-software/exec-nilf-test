// Copyright (C) 2008 - 2026 Execute Software. All rights reserved.
// SPDX-License-Identifier: MIT
#pragma once

#include "../nilbuild/process.hpp"
#include "../common/strict_json.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <optional>
#include <random>
#include <set>
#include <string_view>

namespace niltest::property {
using nil::detail::json;
using inputs = std::vector<std::uint32_t>;
using results = std::vector<nilbuild::process_result>;
constexpr std::uint32_t max_bound = 2147483647;
constexpr std::uint32_t max_trials = 256;
constexpr std::size_t max_draws = 10000;
constexpr std::size_t max_shrinks = 64;
constexpr std::size_t max_run_retries = 10000;

inline std::uint64_t decimal(std::string_view text, std::uint64_t maximum, const char *label) {
  std::uint64_t value = 0;
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() ||
      (text.size() > 1 && text.front() == '0') || value > maximum)
    throw std::runtime_error(std::string("invalid ") + label + ": expected 0.." + std::to_string(maximum));
  return value;
}

inline bool valid_id(const std::string &id) {
  return id.size() >= 9 && id.size() <= 24 && id.rfind("niltest-", 0) == 0 &&
         id.find_first_not_of("0123456789abcdef", 8) == std::string::npos;
}

using provider_set = std::set<std::string>;
constexpr std::size_t max_providers = 8, max_provider_bytes = 63;
inline void select_provider(provider_set &providers, const std::string &name) {
  if (name == "time.now") throw std::runtime_error("time.now requires --clock-ms");
  if (name.empty() || name.size() > max_provider_bytes)
    throw std::runtime_error("expected a provider name of 1..63 bytes");
  bool first = true;
  for (char ch : name) {
    const bool lower = ch >= 'a' && ch <= 'z';
    const bool suffix = ch == '.' || ch == '_' || (ch >= '0' && ch <= '9');
    if (!lower && (first || !suffix)) throw std::runtime_error("invalid provider name");
    first = ch == '.';
  }
  if (first) throw std::runtime_error("invalid provider name");
  if (providers.size() >= max_providers) throw std::runtime_error("at most eight providers can be selected");
  if (!providers.insert(name).second) throw std::runtime_error("duplicate provider: " + name);
}

inline inputs bounds(const json &test) {
  const auto found = test.object.find("bounds");
  if (test.at("kind").text != "property") {
    if (found != test.object.end()) throw std::runtime_error("unexpected generator bounds on ordinary test");
    return {};
  }
  if (!valid_id(test.at("id").text)) throw std::runtime_error("invalid generated test id");
  if (found == test.object.end() || found->second.type != json::kind::array ||
      found->second.array.empty() || found->second.array.size() > 8)
    throw std::runtime_error("a generated test requires 1..8 bounds");
  inputs limits;
  for (const auto &item : found->second.array) {
    if (item.type != json::kind::number) throw std::runtime_error("expected a numeric generator bound");
    const auto bound = decimal(item.text, max_bound, "generator bound");
    if (!bound) throw std::runtime_error("zero generator bound");
    limits.push_back(static_cast<std::uint32_t>(bound));
  }
  return limits;
}

inline std::string join(const inputs &values) {
  std::string result;
  for (auto value : values) {
    if (!result.empty()) result += ',';
    result += std::to_string(value);
  }
  return result;
}

inline std::vector<std::string> split(const std::string &text, char delimiter) {
  std::vector<std::string> result;
  std::size_t start = 0;
  while (true) {
    const auto end = text.find(delimiter, start);
    result.push_back(text.substr(start, end - start));
    if (end == std::string::npos) return result;
    start = end + 1;
  }
}

// Tokens supply data only. The colon separates provider IDs (which may
// contain periods) from the original dot-delimited replay fields.
struct example {
  std::string id, target, clock;
  std::uint32_t seed = 0, trial = 0;
  inputs limits, values;
  provider_set providers;

  std::string token() const {
    std::string result = (providers.empty() ? "np1." : "np2.") + id + "." + target +
        "." + (clock.empty() ? "live" : clock) + "." + std::to_string(seed) + "." +
        std::to_string(trial) + "." + join(limits) + "." + join(values);
    char separator = ':';
    for (const auto &name : providers) {
      result += separator;
      result += name;
      separator = ',';
    }
    return result;
  }

  static example parse(const std::string &token) {
    constexpr std::size_t base_limit = 256;
    if (token.size() > base_limit + max_providers * (max_provider_bytes + 1))
      throw std::runtime_error("replay token is too long");
    const auto separator = token.find(':');
    const auto base = token.substr(0, separator);
    if (base.size() > base_limit) throw std::runtime_error("replay token is too long");
    const auto fields = split(base, '.');
    if (fields.size() != 8 || fields[0] != (separator == std::string::npos ? "np1" : "np2") ||
        !valid_id(fields[1]) ||
        (fields[2] != "vm" && fields[2] != "native" && fields[2] != "all"))
      throw std::runtime_error("invalid replay token");
    example replay;
    if (separator != std::string::npos) {
      for (const auto &name : split(token.substr(separator + 1), ',')) {
        if (!replay.providers.empty() && name <= *replay.providers.rbegin())
          throw std::runtime_error("replay providers must be unique and sorted");
        select_provider(replay.providers, name);
      }
    }
    replay.id = fields[1];
    replay.target = fields[2];
    if (fields[3] != "live") {
      decimal(fields[3], INT64_MAX, "replay clock");
      replay.clock = fields[3];
    }
    replay.seed = static_cast<std::uint32_t>(decimal(fields[4], UINT32_MAX, "replay seed"));
    replay.trial = static_cast<std::uint32_t>(decimal(fields[5], max_trials - 1, "replay trial"));
    const auto ranges = split(fields[6], ','), draws = split(fields[7], ',');
    if (ranges.size() != draws.size() || ranges.size() > 8)
      throw std::runtime_error("invalid replay input count");
    for (std::size_t i = 0; i < ranges.size(); ++i) {
      const auto limit = decimal(ranges[i], max_bound, "replay bound");
      if (!limit) throw std::runtime_error("zero replay bound");
      replay.limits.push_back(static_cast<std::uint32_t>(limit));
      replay.values.push_back(static_cast<std::uint32_t>(decimal(draws[i], limit - 1, "replay value")));
    }
    return replay;
  }
};

struct settings {
  std::uint32_t seed = 0, trials = 16;
  std::string clock;
  provider_set providers;
  std::optional<example> replay;
  bool shrink = true, requested = false;
};

// The engine sequence is standardized. Avoid implementation-specific distributions.
// Use the same streams for equivalent tests in different frontends and on both routes.
inline inputs generate(const inputs &limits, std::mt19937 &random, std::uint32_t trial) {
  inputs values;
  for (const auto bound : limits) {
    if (trial == 1) values.push_back(0);
    else if (trial == 2) values.push_back(bound - 1);
    else {
      const auto threshold = (std::uint32_t{0} - bound) % bound;
      std::uint32_t x;
      do { x = static_cast<std::uint32_t>(random()); } while (x < threshold);
      values.push_back(x % bound);
    }
  }
  return values;
}

inline bool completed(const nilbuild::process_result &r) {
  return r.started && !r.cancelled && !r.timed_out && !r.output_limited && !r.signal;
}

inline bool mismatch(const results &r) {
  return r.size() == 2 && completed(r[0]) && completed(r[1]) &&
         r[0].status == 77 && r[1].status == 77 &&
         (r[0].output != r[1].output || r[0].error != r[1].error);
}

// Only reduce stable assertion failures or a difference between two successful
// routes. A different source location, timeout, signal or process error cannot
// stand in for a failing assertion. Values following the assertion may vary.
inline std::vector<std::string> signature(const results &r) {
  // Preserve the exact disagreeing bytes. Two different output differences
  // (e.g. unstable timestamps) must not be mistaken for the same failure.
  if (mismatch(r)) {
    const bool out = r[0].output != r[1].output, err = r[0].error != r[1].error;
    return {"mismatch", out ? r[0].output : "", out ? r[1].output : "",
            err ? r[0].error : "", err ? r[1].error : ""};
  }
  std::vector<std::string> keys;
  bool failed = false;
  for (const auto &item : r) {
    if (!completed(item)) return {};
    if (item.status == 77) { keys.emplace_back(); continue; }
    if (item.status != 1) return {};
    // User diagnostics before the panic may depend on the input.
    const auto start = item.error.rfind("runtime error: panic: ");
    if (start == std::string::npos) return {};
    const auto marker = item.error.find(": assertion failed: assert.", start);
    if (marker == std::string::npos) return {};
    const auto end = item.error.find("; actual=", marker);
    if (end == std::string::npos) return {};
    keys.push_back(item.error.substr(start, end - start));
    failed = true;
  }
  return failed ? keys : std::vector<std::string>{};
}

struct outcome {
  example sample;
  inputs original;
  results observed;
  std::vector<std::int64_t> elapsed;
  std::size_t trials = 0, attempts = 0;
  std::string reduction = "none";
};

inline outcome run(const std::string &id, const std::string &target, const inputs &limits,
                   const settings &config, const std::vector<nilbuild::process_command> &commands,
                   std::size_t jobs, nilbuild::process_options &options, std::size_t &retries) {
  outcome out;
  out.sample = example{id, target, config.clock, config.seed, 0, limits, {}, config.providers};
  out.elapsed.resize(commands.size());
  auto execute = [&](const inputs &values, std::chrono::milliseconds timeout) {
    auto children = commands;
    for (auto &child : children)
      for (const auto value : values) child.args.push_back(std::to_string(value));
    auto child_options = options;
    child_options.time_limit = timeout;
    auto observed = nilbuild::execute_many(children, jobs, child_options);
    for (std::size_t i = 0; i < observed.size(); ++i) {
      options.total_output_limit -= observed[i].output.size() + observed[i].error.size();
      out.elapsed[i] += observed[i].duration_ms;
    }
    return observed;
  };
  std::mt19937 random(config.seed);
  for (std::uint32_t n = 0; n < config.trials; ++n) {
    if (config.replay) out.sample = *config.replay;
    else {
      out.sample.trial = n;
      out.sample.values = generate(limits, random, n);
    }
    ++out.trials;
    out.original = out.sample.values;
    out.observed = execute(out.original, options.time_limit);
    if (config.replay || nilbuild::pending_signal) return out;
    if (mismatch(out.observed) || !std::all_of(out.observed.begin(), out.observed.end(),
          [](const auto &r) { return completed(r) && r.status == 77; })) break;
  }
  const auto failure = signature(out.observed);
  if (!config.shrink || failure.empty()) return out;
  using namespace std::chrono;
  const auto deadline = steady_clock::now() + std::min(options.time_limit, milliseconds(5000));
  auto retry = [&](const inputs &candidate) -> std::optional<bool> {
    const auto left = duration_cast<milliseconds>(deadline - steady_clock::now());
    if (left.count() < 1 || out.attempts >= max_shrinks || !retries || nilbuild::pending_signal ||
        !options.total_output_limit) return std::nullopt;
    // With one job the routes run sequentially. Bound both together.
    const auto budget = left / (jobs == 1 ? static_cast<int>(commands.size()) : 1);
    if (budget.count() < 1) return std::nullopt;
    --retries;
    ++out.attempts;
    auto observed = execute(candidate, budget);
    if (nilbuild::pending_signal || std::any_of(observed.begin(), observed.end(),
          [](const auto &r) { return !completed(r); })) return std::nullopt;
    if (signature(observed) != failure) return false;
    out.sample.values = candidate;
    out.observed = std::move(observed);
    return true;
  };
  auto repeated = retry(out.original);
  if (!repeated || !*repeated) {
    out.reduction = repeated ? "unstable" : "stopped";
    return out;
  }
  out.reduction = "finished";
  for (std::size_t i = 0; i < limits.size(); ++i) {
    // Try zero, then bisect toward the smallest still-failing coordinate.
    std::uint32_t low = 0;
    while (low < out.sample.values[i]) {
      auto candidate = out.sample.values;
      candidate[i] = low == 0 ? 0 : low + (candidate[i] - low) / 2;
      auto reduced = retry(candidate);
      if (!reduced) { out.reduction = "stopped"; return out; }
      if (!*reduced) low = candidate[i] + 1;
    }
  }
  return out;
}
} // namespace niltest::property
