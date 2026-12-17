# CocoaPods support for the mockingbird_macos plugin. It builds what
# mockingbird_macos/Package.swift describes: the defines, header paths, excluded
# files and the ONNX Runtime build are read from that manifest, so the two ways
# to build the plugin cannot drift apart.
require 'digest'
require 'fileutils'

package = 'mockingbird_macos'
native = "#{package}/Sources/mockingbird_native"
manifest = File.read(File.join(__dir__, package, 'Package.swift'))
defines = manifest.scan(/\.define\("(\w+)", to: "(\w+)"\)/).uniq
header_paths = manifest.scan(/\.headerSearchPath\("([^"]+)"\)/).flatten.uniq
excluded = manifest.scan(/^    "(third_party[^"]+)",$/).flatten
runtime_url = manifest[/url: "([^"]+)"/, 1]
runtime_sha = manifest[/checksum: "(\h{64})"/, 1]

# Flutter installs plugins as local pods, for which CocoaPods never runs
# prepare_command, so the runtime is fetched when the spec is read: once per
# version, over TLS, and only if it matches the manifest's checksum.
frameworks = File.join(__dir__, 'Frameworks')
stamp = File.join(frameworks, runtime_sha)
unless File.exist?(stamp)
  archive = File.join(frameworks, 'onnxruntime.zip')
  FileUtils.rm_rf(frameworks)
  FileUtils.mkdir_p(frameworks)
  system('curl', '-fsSL', '--retry', '3', '-o', archive, runtime_url) ||
    raise("#{package}: could not download #{runtime_url}")
  unless Digest::SHA256.file(archive).hexdigest == runtime_sha
    FileUtils.rm_rf(frameworks)
    raise "#{package}: #{runtime_url} does not match its checksum"
  end
  system('unzip', '-q', archive, '-d', frameworks) ||
    raise("#{package}: could not unpack #{archive}")
  FileUtils.rm(archive)
  FileUtils.touch(stamp)
end

Pod::Spec.new do |s|
  s.name          = package
  s.version       = '0.4.0'
  s.summary       = 'macOS implementation of the mockingbird Flutter plugin.'
  s.homepage      = 'https://github.com/Crdzbird/MockingBird'
  s.license       = { :type => 'MIT', :file => '../LICENSE' }
  s.author        = { 'crdzbird' => 'noreply@github.com' }
  s.source        = { :path => '.' }
  s.platform      = :osx, '12.0'
  s.swift_version = '5.0'
  s.dependency 'FlutterMacOS'

  s.source_files = [
    "#{package}/Sources/#{package}/**/*.swift",
    "#{native}/include/mockingbird/*.h",
    "#{native}/src/**/*.{c,cpp,mm}",
    "#{native}/apple/*.m",
    "#{native}/third_party/libfvad/src/**/*.c",
    "#{native}/third_party/pffft/{pffft,pffft_common}.c",
    "#{native}/third_party/rnnoise/src/**/*.c",
    "#{native}/third_party/opus/{celt,silk,src}/**/*.c",
  ]
  s.public_header_files = "#{native}/include/mockingbird/*.h"
  s.exclude_files = ["#{native}/src/capture/miniaudio_impl.c"] + excluded.map do |path|
    File.extname(path).empty? ? "#{native}/#{path}/**/*" : "#{native}/#{path}"
  end

  s.vendored_frameworks = 'Frameworks/onnxruntime.xcframework'
  s.frameworks = 'CoreFoundation', 'CoreAudio', 'AudioToolbox', 'AVFoundation'
  s.library = 'c++'

  # The header map is off because RNNoise and Opus have headers of the same
  # name; each source must find its own.
  s.pod_target_xcconfig = {
    'DEFINES_MODULE' => 'YES',
    'USE_HEADERMAP' => 'NO',
    'GCC_WARN_INHIBIT_ALL_WARNINGS' => 'YES',
    'CLANG_CXX_LANGUAGE_STANDARD' => 'c++20',
    'GCC_C_LANGUAGE_STANDARD' => 'c11',
    'GCC_SYMBOLS_PRIVATE_EXTERN' => 'YES',
    'GCC_PREPROCESSOR_DEFINITIONS' => defines.map { |name, value| "#{name}=#{value}" }.join(' '),
    'HEADER_SEARCH_PATHS' => (['include'] + header_paths).map { |path|
      "\"$(PODS_TARGET_SRCROOT)/#{native}/#{path}\""
    }.push("\"${PODS_XCFRAMEWORKS_BUILD_DIR}/#{package}/Headers\"").join(' '),
  }

  # dart:ffi looks the C ABI up in the running process; this keeps its symbols
  # visible when the pod is linked statically into the app.
  s.user_target_xcconfig = { 'OTHER_LDFLAGS' => '-Wl,-export_dynamic' }
end
