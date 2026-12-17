# A stand-in for Microsoft's onnxruntime-c pod, whose download host serves a
# certificate for another name: the same version, from their GitHub release.
# ORT_POD_VERSION picks the version the package under test asks for.
digests = {
  '1.22.0' => 'cab6dcbd77e7ec775390e7b73a8939d45fec3379b017c7cb74f5b204c1a1cc07',
  '1.24.1' => 'c2969315cd9ce0f5fa04f6b53ff72cb92f87f7dcf38e88cacfa40c8f983fbba9',
  '1.24.2' => '0af4fa503e8ea285245b47ee42d0a7461b8156a81270857da0c1d4ecf858abde',
}

Pod::Spec.new do |s|
  s.name = 'onnxruntime-c'
  s.version = ENV.fetch('ORT_POD_VERSION')
  s.summary = 'ONNX Runtime for macOS on Apple silicon.'
  s.homepage = 'https://github.com/microsoft/onnxruntime'
  s.license = { :type => 'MIT', :file => 'LICENSE' }
  s.author = 'Microsoft'
  s.source = {
    :http => "#{s.homepage}/releases/download/v#{s.version}/onnxruntime-osx-arm64-#{s.version}.tgz",
    :sha256 => digests.fetch(s.version.to_s),
  }
  s.platform = :osx, '13.3'
  s.source_files = 'include/**/*.h'
  s.vendored_libraries = "lib/libonnxruntime.#{s.version}.dylib"
end
