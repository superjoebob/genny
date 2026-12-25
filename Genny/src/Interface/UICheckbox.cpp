#include "UICheckbox.h"
#include "UIBitmap.h"
#include "../resource.h"
#include "IndexBaron.h"
#include "GennyVST.h"
#include "UIContextMenu.h"

UICheckbox::UICheckbox (const CRect& size, IControlListener* listener, int32_t tag, UTF8StringPtr title, GennyInterface* iface, CBitmap* bitmap, int32_t style)
	:CCheckBox(size, listener, tag, title, bitmap, style),
	 GennyInterfaceObject(iface),
	 _showHints(true),
	controlModifier(false)
{
	this->setWheelInc(1.0f);
	}

UICheckbox::~UICheckbox()
{
}


CMouseEventResult UICheckbox::onMouseUp(CPoint& where, const CButtonState& buttons)
{
	if (buttons.getModifierState() == CButton::kControl)
		controlModifier = true;
	else
		controlModifier = false;


	if (buttons.isRightButton())
	{
		onMouseUpContext(tag);
		return kMouseEventHandled;
	}
	else
	{
		return CCheckBox::onMouseUp(where, buttons);
	}
}

CMouseEventResult UICheckbox::onMouseMoved(CPoint& where, const CButtonState& buttons)
{
	if (buttons.isRightButton())
		return kMouseEventHandled;

	return CCheckBox::onMouseMoved(where, buttons);
}

CMouseEventResult UICheckbox::onMouseDown(CPoint& where, const CButtonState& buttons)
{
	if (buttons.isRightButton())
		return kMouseEventHandled;
	else
		return CCheckBox::onMouseDown(where, buttons);
}

CMouseEventResult UICheckbox::onMouseEntered(CPoint& where, const CButtonState& buttons)
{
	if(_showHints)
		getInterface()->hoverControl(this);

	return CCheckBox::onMouseEntered(where, buttons);
}

CMouseEventResult UICheckbox::onMouseExited(CPoint& where, const CButtonState& buttons)
{
	if (_showHints)
		getInterface()->unhoverControl(this);

	return CCheckBox::onMouseExited(where, buttons);
}

bool UICheckbox::onWheel(const CPoint& where, const CMouseWheelAxis& axis, const float& distance, const CButtonState& buttons)
{
	return CCheckBox::onWheel(where, axis, distance, buttons);
}
