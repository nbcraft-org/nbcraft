#include "Mesh.hpp"
#include "GlobalConstantBufferManager.hpp"
#include "RenderContextImmediate.hpp"
#include "RenderMaterial.hpp"
#include "QuadIndexBuffer.hpp"
#include "MatrixStack.hpp"

using namespace mce;

namespace
{
    constexpr unsigned int IMMEDIATE_BUFFER_SIZE = 0x100000; // 1 MB shared dynamic vertex buffer
}

Mesh::Mesh()
    : m_vertexCount(0)
    , m_vertexFormat(VertexFormat::EMPTY)
    , m_indexCount(0)
    , m_indexSize(0)
    , m_primitiveMode(PRIMITIVE_MODE_NONE)
    , m_pRawData(nullptr)
{
}

Mesh::Mesh(const VertexFormat& vertexFormat, unsigned int vertexCount, unsigned int indexCount, uint8_t indexSize, PrimitiveMode primitiveMode, ByteBuffer& data, bool temporary)
    : m_vertexCount(vertexCount)
    , m_vertexFormat(vertexFormat)
    , m_indexCount(indexCount)
    , m_indexSize(indexSize)
    , m_primitiveMode(primitiveMode)
    , m_pRawData(temporary ? &data : nullptr)
{
    RenderContext& context = RenderContextImmediate::get();
    m_vertexBufferState.createVertexBufferState(context, vertexFormat);

    if (!temporary && !loadRawData(context, data))
    {
        assert(false);
        reset();
    }
}

Mesh::~Mesh()
{
    reset();
}

void Mesh::_move(Mesh& other)
{
    m_vertexBuffer = other.m_vertexBuffer;
    m_indexBuffer = other.m_indexBuffer;
    m_vertexCount = other.m_vertexCount;
    m_vertexFormat = other.m_vertexFormat;
    std::swap(m_vertexBufferState, other.m_vertexBufferState);
    m_indexCount = other.m_indexCount;
    m_indexSize = other.m_indexSize;
    m_primitiveMode = other.m_primitiveMode;
    m_pRawData = other.m_pRawData;

    other.m_vertexFormat = VertexFormat::EMPTY;
    other.m_indexCount = 0;
    other.m_vertexCount = 0;
    other.m_pRawData = nullptr;
}

void Mesh::reset()
{
    m_vertexBuffer.releaseBuffer();
    m_indexBuffer.releaseBuffer();
    m_vertexCount = 0;
    m_indexCount = 0;
    m_primitiveMode = PRIMITIVE_MODE_NONE;
    m_vertexFormat = VertexFormat::EMPTY;
    m_indexSize = 0;
    m_pRawData = nullptr;
}

bool Mesh::loadRawData(RenderContext& context, ByteBuffer& data)
{
    if (!data || m_vertexCount <= 2 || m_primitiveMode == PRIMITIVE_MODE_NONE || !m_vertexFormat)
        return false;

    data.orphan(); // orphan so the vertex buffer can take ownership

    const unsigned int vertexSize = m_vertexFormat.getVertexSize();
    m_vertexBuffer.createVertexBuffer(context, vertexSize, data, m_vertexCount);

    assert(m_indexCount == 0);
    return true;
}

void Mesh::render(const MaterialPtr& materialPtr, unsigned int startOffset, unsigned int count)
{
    const bool temporary = (m_pRawData != nullptr);

    // Быстрый выход до обращения к RenderContext и драйверу GPU
    if (!m_vertexFormat || m_vertexCount == 0 || (!temporary && !m_vertexBuffer.isValid()))
        return;

    const unsigned int vertexCount = (count > 0) ? count : m_vertexCount;
    if (vertexCount == 0)
        return;

    RenderContext& context = RenderContextImmediate::get();

    if (temporary)
    {
        ImmediateBuffer& immediateBuffer = context.m_immediateBuffer;
        if (!immediateBuffer.isValid())
        {
            ByteBuffer nothing;
            immediateBuffer.createDynamicBuffer(context, 1, nothing, IMMEDIATE_BUFFER_SIZE, BUFFER_TYPE_VERTEX);
        }

        const unsigned int vertexSize = m_vertexFormat.getVertexSize();
        immediateBuffer.updateBuffer(context, vertexSize, *m_pRawData, vertexCount);
    }
    else
    {
        m_vertexBuffer.bindBuffer(context);
    }

    GlobalConstantBufferManager::getInstance().refreshWorldConstants();

    if (materialPtr)
    {
        materialPtr->useWith(context, m_vertexFormat, m_pRawData);
#ifdef FEATURE_GFX_SHADERS
        materialPtr->m_pShader->validateVertexFormat(m_vertexFormat);
#endif
    }
    else
    {
        assert(!"Attempted to render Mesh with NULL MaterialPtr. Maybe a material failed to load?");
        return;
    }

    m_vertexBufferState.bindVertexBufferState(context);

    if (m_primitiveMode == PRIMITIVE_MODE_QUAD_LIST)
    {
        const uint8_t indexSize = m_indexSize;
        Buffer& quadIndexBuffer = QuadIndexBuffer::get(context, m_vertexCount, indexSize);
        quadIndexBuffer.bindBuffer(context);

        const unsigned int indexCountToDraw = (count > 0) ? count : (m_vertexCount >> 2) * 6; // 6 vertices per quad
        context.drawIndexed(m_primitiveMode, indexCountToDraw, startOffset, indexSize);
    }
    else if (m_indexCount > 0)
    {
        m_indexBuffer.bindBuffer(context);

        const unsigned int indexCountToDraw = (count > 0) ? count : m_indexCount;
        context.drawIndexed(m_primitiveMode, indexCountToDraw, startOffset, m_indexSize);
    }
    else
    {
        context.draw(m_primitiveMode, startOffset, vertexCount);
    }
}

bool Mesh::isValid() const
{
    return (m_vertexCount > 0) && m_vertexFormat && (isTemporary() || m_vertexBuffer.isValid());
}

bool Mesh::isTemporary() const
{
    return m_pRawData != nullptr;
}

void Mesh::clearGlobalBuffers()
{
    // Empty on OGL and DX11
}
