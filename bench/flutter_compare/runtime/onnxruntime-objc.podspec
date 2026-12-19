# A stand-in for Microsoft's onnxruntime-objc pod: the same sources, from the
# tag on GitHub, over the onnxruntime-c stand-in next to this file.
Pod::Spec.new do |s|
  s.name = 'onnxruntime-objc'
  s.version = ENV.fetch('ORT_POD_VERSION')
  s.summary = 'The Objective-C binding of ONNX Runtime.'
  s.homepage = 'https://github.com/microsoft/onnxruntime'
  s.license = { :type => 'MIT', :file => 'LICENSE' }
  s.author = 'Microsoft'
  s.source = { :http => "#{s.homepage}/archive/refs/tags/v#{s.version}.tar.gz" }
  s.platform = :osx, '13.3'
  s.static_framework = true
  s.dependency 'onnxruntime-c', s.version.to_s
  s.requires_arc = true
  s.compiler_flags = '-std=c++17', '-fobjc-arc-exceptions'
  s.source_files = 'objectivec/include/*.h', 'objectivec/*.{h,m,mm}'
  s.public_header_files = 'objectivec/include/*.h'
  s.exclude_files = 'objectivec/**/*{training,checkpoint}*'
  s.pod_target_xcconfig = {
    'HEADER_SEARCH_PATHS' => '"${PODS_TARGET_SRCROOT}/objectivec"',
  }
end
