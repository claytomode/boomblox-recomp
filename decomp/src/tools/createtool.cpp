// ToolData::CreateTool (0x80126878) and the small tool constructors/destructors.
#include "tools.h"

class BeamTool : public Tool {
public:
    char m_pad280[0x3C0 - 0x280];
    BeamTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data);         // 0x8014D818
};
class BuildTool : public Tool {
public:
    char m_pad280[0x3B0 - 0x280];
    BuildTool(InputHub* hub, ToolContext* context, ToolOwner* owner, ToolData* data);  // 0x8014EB24
};
class HammerTool : public ProjectileTool {
public:
    char m_pad2C0[0x330 - 0x2C0];
    HammerTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data);       // 0x80154E78
};

bool StringEquals(const char* a, const char* b);   // 0x8009A614

extern const char* s_classThrowProjectileTool;      // 0x805E197C
extern const char* s_classThrowProjectileLobTool;   // 0x805E1980
extern const char* s_classProjectileTool;           // 0x805E1984
extern const char* s_classConstraintTool;           // 0x805E1988
extern const char* s_classBeamTool;                 // 0x805E198C
extern const char* s_classBuildTool;                // 0x805E1990
extern const char* s_classHammerTool;               // 0x805E1994
extern const char* s_classColorWheelTool;           // 0x805E1998
extern const char* s_classHoseTool;                 // 0x805E199C

// 0x80126878
Tool* ToolData::CreateTool(InputHub* hub, ToolContext* context, ToolOwner* owner) {
    const char* name = m_className;
    if (StringEquals(s_classThrowProjectileTool, name)) {
        Tool* tool = new ("PQRS::Data::ToolData::ThrowProjectileTool::HeapMem")
            ThrowProjectileTool(hub, context->m_index, owner, this);
        tool->Init();
        return tool;
    }
    if (StringEquals(s_classThrowProjectileLobTool, name)) {
        ThrowProjectileTool* tool = new ("PQRS::Data::ToolData::ThrowProjectileTool::HeapMem")
            ThrowProjectileTool(hub, context->m_index, owner, this);
        tool->Init();
        tool->SetLob();
        return tool;
    }
    if (StringEquals(s_classHoseTool, name)) {
        Tool* tool = new ("PQRS::Data::ToolData::HoseTool::HeapMem")
            HoseTool(hub, context->m_index, owner, this);
        tool->Init();
        return tool;
    }
    if (StringEquals(s_classProjectileTool, name)) {
        Tool* tool = new ("PQRS::Data::ToolData::ProjectileTool::HeapMem")
            ProjectileTool(hub, context->m_index, owner, this);
        tool->Init();
        return tool;
    }
    if (StringEquals(s_classConstraintTool, name)) {
        Tool* tool = new ("PQRS::Data::ToolData::ConstraintTool::HeapMem")
            ConstraintTool(hub, context->m_index, owner, this);
        tool->Init();
        return tool;
    }
    if (StringEquals(s_classBeamTool, name)) {
        Tool* tool = new ("PQRS::Data::ToolData::BeamTool::HeapMem")
            BeamTool(hub, context->m_index, owner, this);
        tool->Init();
        return tool;
    }
    if (StringEquals(s_classBuildTool, name)) {
        Tool* tool = new ("PQRS::Data::ToolData::BuildTool::HeapMem")
            BuildTool(hub, context, owner, this);
        tool->Init();
        return tool;
    }
    if (StringEquals(s_classHammerTool, name)) {
        Tool* tool = new ("PQRS::Data::ToolData::HammerTool::HeapMem")
            HammerTool(hub, context->m_index, owner, this);
        tool->Init();
        return tool;
    }
    if (StringEquals(s_classColorWheelTool, name)) {
        Tool* tool = new ("PQRS::Data::ToolData::ColorWheelTool::HeapMem")
            ColorWheelTool(hub, context->m_index, owner, this);
        tool->Init();
        return tool;
    }
    return 0;
}

// 0x80126C2C
void Tool::Init() {}

// 0x80151504
ColorWheelTool::ColorWheelTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data)
    : Tool(hub, index, owner, data) {}

// 0x80151540
ColorWheelTool::~ColorWheelTool() {}

// 0x80151884
ConstraintTool::ConstraintTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data)
    : Tool(hub, index, owner, data), m_284(0.0f), m_288(0.0f), m_294(0), m_298(0), m_2FC(false),
      m_2FD(false), m_310(0), m_318(false), m_319(0xFF) {}

// 0x80151938
ConstraintTool::~ConstraintTool() {
    OnActivateReleased(true, 0.0f);
    Shutdown();
    m_290 = 0;
}

// 0x80156234
HoseTool::HoseTool(InputHub* hub, int index, ToolOwner* owner, ToolData* data)
    : ProjectileTool(hub, index, owner, data) {}

// 0x80156270
HoseTool::~HoseTool() {}
