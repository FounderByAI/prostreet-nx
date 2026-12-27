#pragma once

#include "shader.h"
#include "shader_code.h"

struct StringBuffer
{
    std::string out;

    template<class... Args>
    void print(fmt::format_string<Args...> fmt, Args&&... args)
    {
        fmt::vformat_to(std::back_inserter(out), fmt.get(), fmt::make_format_args(args...));
    }

    template<class... Args>
    void println(fmt::format_string<Args...> fmt, Args&&... args)
    {
        fmt::vformat_to(std::back_inserter(out), fmt.get(), fmt::make_format_args(args...));
        out += '\n';
    }
};

struct ShaderRecompiler : StringBuffer
{
    uint32_t indentation = 0;
    bool isPixelShader = false;
    const uint8_t* constantTableData = nullptr;
    std::unordered_map<uint32_t, VertexElement> vertexElements;
#ifdef NFSPS_FRAME
    std::unordered_map<uint32_t, uint32_t> vertexInputLocations;
#endif
    std::unordered_map<uint32_t, std::string> interpolators;
    std::unordered_map<uint32_t, const ConstantInfo*> float4Constants;
    std::unordered_map<uint32_t, const char*> boolConstants;
    std::unordered_map<uint32_t, const char*> samplers;
    std::unordered_map<uint32_t, uint32_t> ifEndLabels;
    uint32_t specConstantsMask = 0;

#ifdef UNLEASHED_RECOMP
    bool hasMtxProjection = false;
    bool hasMtxPrevInvViewProjection = false;
#endif

    void indent()
    {
        for (uint32_t i = 0; i < indentation; i++)
            out += '\t';
    }

    int predAbierto_ = -1;

    size_t marcaCierre_ = std::string::npos;
    size_t finCierre_ = std::string::npos;
    int cierreCondicion_ = -1;

    bool reabrirCierre(int quiero)
    {
        if (predAbierto_ >= 0 || cierreCondicion_ != quiero)
            return false;
        if (finCierre_ == std::string::npos || finCierre_ != out.size())
            return false;
        out.resize(marcaCierre_);
        ++indentation;
        marcaCierre_ = finCierre_ = std::string::npos;
        return true;
    }

    void anotarCierreCf(size_t marcaLlave, int condicion)
    {
        if (condicion >= 0 && predGarantizado_ == condicion)
        {
            marcaCierre_ = marcaLlave;
            finCierre_ = out.size();
            cierreCondicion_ = condicion;
        }
        else
        {
            marcaCierre_ = finCierre_ = std::string::npos;
        }
    }

    int predGarantizado_ = -1;

    void abrirPredicado(bool condicion)
    {
        const int quiero = condicion ? 1 : 0;
        if (predAbierto_ == quiero)
            return;
        if (predAbierto_ < 0 && predGarantizado_ == quiero)
            return;
        if (reabrirCierre(quiero))
        {
            predAbierto_ = quiero;
            return;
        }
        cerrarPredicado();
        indent();
        println("if ({}p0)", condicion ? "" : "!");
        indent();
        out += "{\n";
        ++indentation;
        predAbierto_ = quiero;
    }

    void cerrarPredicado()
    {
        if (predAbierto_ < 0)
            return;
        --indentation;
        const size_t marca = out.size();
        indent();
        out += "}\n";
        marcaCierre_ = marca;
        finCierre_ = out.size();
        cierreCondicion_ = predAbierto_;
        predAbierto_ = -1;
    }

    void cerrarSiEscribePredicado(size_t marca)
    {
        if (out.find("p0 = ", marca) == std::string::npos)
            return;
        cerrarPredicado();
        predGarantizado_ = -1;
        marcaCierre_ = finCierre_ = std::string::npos;
    }

    void printDstSwizzle(uint32_t dstSwizzle, bool operand);
    void printDstSwizzle01(uint32_t dstRegister, uint32_t dstSwizzle);

    void recompile(const VertexFetchInstruction& instr, uint32_t address);
    void recompile(const TextureFetchInstruction& instr, bool bicubic);
    void recompile(const AluInstruction& instr);

    void recompile(const uint8_t* shaderData, const std::string_view& include);
};
