#include "UIKnob.h"
#include "UIBitmap.h"
#include "../resource.h"
#include "IndexBaron.h"
#include "GennyVST.h"
#include "UIContextMenu.h"

UIKnob::UIKnob (const CRect& size, IControlListener* listener, int32_t tag, int32_t subPixmaps, CCoord heightOfOneImage, CBitmap* background, GennyInterface* iface, const CPoint& offset):
	CAnimKnob(size, listener, tag, subPixmaps, heightOfOneImage, background, offset),
	GennyInterfaceObject(iface)
{
	_interface = iface;
	}

UIKnob::~UIKnob()
{
}

CMouseEventResult UIKnob::onMouseUp (CPoint& where, const CButtonState& buttons)
{

	if (buttons.isRightButton())
	{
		onMouseUpContext(tag);
		return kMouseEventHandled;
	}
	return CAnimKnob::onMouseUp(where, buttons);
}

CMouseEventResult UIKnob::onMouseMoved(CPoint& where, const CButtonState& buttons)
{
	if (buttons.isRightButton())
		return kMouseEventHandled;

	return CAnimKnob::onMouseMoved(where, buttons);
}

CMouseEventResult UIKnob::onMouseDown (CPoint& where, const CButtonState& buttons)
{
	if(buttons.isRightButton())
		return kMouseEventHandled;
	else 
		return CAnimKnob::onMouseDown(where, buttons);
}

CMouseEventResult UIKnob::onMouseEntered(CPoint& where, const CButtonState& buttons)
{
	getInterface()->hoverControl(this);
	return CAnimKnob::onMouseEntered(where, buttons);
}

CMouseEventResult UIKnob::onMouseExited(CPoint& where, const CButtonState& buttons)
{
	getInterface()->unhoverControl(this);
	return CAnimKnob::onMouseExited(where, buttons);
}

void UIKnob::setValue(float val)
{
	//if (directParent != nullptr)
	//	directParent->childValueChanged();

	CAnimKnob::setValue(val);
}