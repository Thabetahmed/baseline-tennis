# Used by build.sh and build_release.sh: gets Godot's C++ bindings and compiles them once.
J=${JOBS:-$(( $(nproc) > 2 ? $(nproc) - 1 : 2 ))}
bindings() { # folder, system, target, more CMake options
  local dir=$1 lib=$1/bin/libgodot-cpp.$2.$3.x86_64.a target=$3; shift 3
  [ -f "$lib" ] && return
  [ -d godot-cpp ] || git clone -q --depth 1 --branch 10.0.1-stable -c advice.detachedHead=false https://github.com/godotengine/godot-cpp
  echo "Building Godot's C++ bindings (first time only, takes a few minutes)..."
  cmake -S godot-cpp -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DGODOTCPP_API_VERSION=4.8 -DGODOTCPP_TARGET=$target \
    -DGODOTCPP_BUILD_PROFILE="$PWD/build_profile.json" "$@" > /dev/null
  nice -n 15 ninja -j $J -C "$dir"
}
