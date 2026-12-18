"""Reports std:: symbols used in a file without the standard header being reachable through
the file's own includes (followed transitively through project headers only)."""
import re, sys, os, glob
root = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
need = {
 'string':['std::string','std::to_string','std::stoi','std::stoll','std::getline'], 'vector':['std::vector'],
 'optional':['std::optional','std::nullopt'], 'memory':['std::unique_ptr','std::make_unique','std::shared_ptr','std::make_shared'],
 'map':['std::map'], 'unordered_map':['std::unordered_map'], 'set':['std::set'], 'functional':['std::function'],
 'sstream':['std::ostringstream','std::istringstream','std::stringstream'], 'algorithm':['std::sort','std::find_if','std::any_of','std::all_of','std::none_of','std::count_if','std::min','std::max','std::remove_if','std::transform','std::find(','std::clamp','std::reverse','std::stable_sort','std::max_element','std::min_element','std::replace'],
 'utility':['std::move','std::pair','std::forward','std::swap'], 'stdexcept':['std::runtime_error','std::invalid_argument','std::logic_error','std::out_of_range'],
 'cstdint':['std::int64_t','std::uint32_t','std::uint8_t','std::uint64_t','int64_t'], 'chrono':['std::chrono'], 'array':['std::array'],
 'mutex':['std::mutex','std::lock_guard'], 'filesystem':['std::filesystem'], 'fstream':['std::ifstream','std::ofstream'],
 'iostream':['std::cout','std::cerr'], 'cctype':['std::isdigit','std::isalpha','std::toupper','std::tolower','std::isspace','std::isalnum'],
 'iomanip':['std::setw','std::setfill','std::setprecision','std::fixed'], 'cstdlib':['std::abs','std::getenv','std::exit'],
 'random':['std::random_device','std::mt19937'], 'numeric':['std::accumulate'], 'cstring':['std::memcpy','std::strlen','std::memset'],
 'exception':['std::exception'], 'cstddef':['std::size_t'], 'string_view':['std::string_view'], 'tuple':['std::tuple','std::tie'],
 'ostream':['std::ostream'], 'initializer_list':['std::initializer_list'], 'cstdio':['std::snprintf','std::printf'], 'ctime':['std::time_t','std::tm','std::strftime','std::mktime'],
 'type_traits':['std::is_base_of','std::enable_if'], 'iterator':['std::back_inserter','std::distance'], 'limits':['std::numeric_limits'], 'atomic':['std::atomic'], 'thread':['std::thread','std::this_thread'],
}
implies = {'string':['cstddef'],'vector':['cstddef','initializer_list'],'sstream':['string','ostream'],'iostream':['ostream'],'fstream':['ostream'],'map':['utility','initializer_list'],'stdexcept':['exception','string'],'memory':['cstddef'],'chrono':['ctime_no'],'ctime':['cstddef'],'cstring':['cstddef'],'cstdio':['cstddef'],'cstdlib':['cstddef'],'filesystem':['string'],'functional':[],'algorithm':['initializer_list'],'utility':['initializer_list'],'array':['cstddef'],'unordered_map':['utility','initializer_list'],'set':['initializer_list'],'optional':[]}
files = [f for pat in ('src/**/*.h','src/**/*.cpp','tests/**/*.h','tests/**/*.cpp') for f in glob.glob(os.path.join(root,pat),recursive=True)]
inc_re = re.compile(r'#include\s+([<"])([^>"]+)[>"]')
cache = {}
def reach(path, seen):
    if path in seen: return set()
    seen.add(path)
    if not os.path.exists(path): return set()
    std=set()
    for kind,name in inc_re.findall(open(path).read()):
        if kind=='<': std.add(name)
        else:
            for base in (os.path.join(root,'src'), os.path.join(root,'tests'), os.path.dirname(path)):
                p=os.path.join(base,name)
                if os.path.exists(p): std |= reach(p, seen); break
    return std
problems=0
for f in sorted(files):
    text=re.sub(r'//.*','',open(f).read())
    have=reach(f,set())
    full=set(have)
    for h in have: full |= set(implies.get(h,[]))
    for header,symbols in need.items():
        if header in full: continue
        used=[s for s in symbols if s in text]
        if used:
            problems+=1; print(f"{os.path.relpath(f,root)}: <{header}> for {used[0]}")
print("problems:",problems)
sys.exit(1 if problems else 0)
