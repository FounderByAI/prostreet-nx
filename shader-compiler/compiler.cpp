#include "translator/shader_recompiler.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <xxhash.h>

#include "dxc/WinAdapter.h"
#include "dxc/dxcapi.h"

HRESULT DllMain();
// DXC starts itself in DllMain, a static constructor. The linker drops it unless something refers to it.
__attribute__((used)) HRESULT (*const kDxcStartup)() = DllMain;

namespace {

constexpr char kCommon[] = {
#embed "translator/shader_prelude.hlsli" suffix(, )
    0};
// This vertex shader reads the vertex index from r0.x, which the Xbox 360 sets before it starts. The hash covers the
// program only: the metadata in front of it is different on every disc edition.
constexpr uint64_t kSmokeVertexShader = 0x4D99E068FAC026EC;

std::vector<uint8_t> g_output;
std::string g_error;

uint32_t ReadWord(const uint8_t* data, size_t offset) {
  return uint32_t(data[offset]) << 24 | uint32_t(data[offset + 1]) << 16 | uint32_t(data[offset + 2]) << 8 |
         data[offset + 3];
}

void ReplaceOnce(std::string& text, std::string_view from, std::string_view to) {
  const size_t at = text.find(from);
  if (at == std::string::npos || text.find(from, at + 1) != std::string::npos) {
    throw std::runtime_error("unexpected smoke shader source");
  }
  text.replace(at, from.size(), to);
}

std::string Translate(const uint8_t* data, size_t size) {
  if (size < 36 || size > 65536) throw std::runtime_error("shader size");
  const uint32_t tag = ReadWord(data, 0), metadata = ReadWord(data, 4), code = ReadWord(data, 8);
  if ((tag & ~0x21u) != 0x102A1100 || metadata < 36 || uint64_t(metadata) + code != size) {
    throw std::runtime_error("shader header");
  }
  for (size_t field : {size_t(16), size_t(24)}) {
    const uint32_t offset = ReadWord(data, field);
    if (offset < 36 || offset >= metadata) throw std::runtime_error("shader metadata");
  }
  ShaderRecompiler translator;
  translator.recompile(data, std::string_view(kCommon, sizeof(kCommon) - 1));
  std::string hlsl(translator.out.data(), translator.out.size());
  if (hlsl.empty()) throw std::runtime_error("empty translation");
  if (XXH3_64bits(data + metadata, code) == kSmokeVertexShader) {
    ReplaceOnce(hlsl, "void main(\n", "void main(\n\tuint iVertexId : SV_VertexID,\n");
    ReplaceOnce(hlsl, "\tfloat4 r0 = 0.0;",
                "\tuint base = NFSMW_UBO ? NFSMW_COMPARTIDA_UINT(488) : "
                "vk::RawBufferLoad<uint>(g_PushConstants.SharedConstants + 488);\n"
                "\tfloat4 r0 = float4(float((iVertexId + base) & 0x00FFFFFFu), 0.0, 0.0, 0.0);");
  }
  return hlsl;
}

void Compile(const std::string& hlsl, bool pixel) {
  static CComPtr<IDxcCompiler3> compiler;
  if (!compiler && FAILED(DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler)))) {
    throw std::runtime_error("DXC did not start");
  }
  const DxcBuffer source{hlsl.data(), hlsl.size(), DXC_CP_UTF8};
  const wchar_t* arguments[] = {L"-E", L"main", L"-T", pixel ? L"ps_6_6" : L"vs_6_6", L"-spirv",
                                L"-fspv-target-env=vulkan1.2", L"-fvk-use-dx-layout", L"-HV", L"2021", L"-O3"};
  CComPtr<IDxcResult> result;
  HRESULT status = compiler->Compile(&source, arguments, UINT32(std::size(arguments)), nullptr, IID_PPV_ARGS(&result));
  if (FAILED(status) || !result) throw std::runtime_error("DXC failed");
  CComPtr<IDxcBlobEncoding> messages;
  result->GetErrorBuffer(&messages);
  if (FAILED(result->GetStatus(&status)) || FAILED(status)) {
    throw std::runtime_error(messages && messages->GetBufferSize()
                                 ? std::string(static_cast<const char*>(messages->GetBufferPointer()),
                                               messages->GetBufferSize())
                                 : "DXC rejected the shader");
  }
  CComPtr<IDxcBlob> code;
  if (FAILED(result->GetResult(&code)) || !code || code->GetBufferSize() < 20 || code->GetBufferSize() % 4) {
    throw std::runtime_error("DXC returned no SPIR-V");
  }
  const auto* bytes = static_cast<const uint8_t*>(code->GetBufferPointer());
  g_output.assign(bytes, bytes + code->GetBufferSize());
  if (ReadWord(g_output.data(), 0) != 0x03022307) throw std::runtime_error("invalid SPIR-V");
}

}  // namespace

extern "C" {

// Returns the SPIR-V size, or 0 on failure (see ErrorText).
__attribute__((export_name("CompileShader"))) uint32_t CompileShader(const uint8_t* data, uint32_t size) {
  g_output.clear();
  g_error.clear();
  try {
    Compile(Translate(data, size), !(data[3] & 1));
    return uint32_t(g_output.size());
  } catch (const std::exception& error) {
    g_error = error.what();
  } catch (...) {
    g_error = "unknown error";
  }
  return 0;
}

__attribute__((export_name("OutputData"))) const uint8_t* OutputData() { return g_output.data(); }
__attribute__((export_name("ErrorText"))) const char* ErrorText() { return g_error.c_str(); }

__attribute__((export_name("HashBytes"))) void HashBytes(const uint8_t* data, uint32_t size, uint8_t* hash) {
  const uint64_t value = XXH3_64bits(data, size);
  std::memcpy(hash, &value, sizeof(value));
}
}
