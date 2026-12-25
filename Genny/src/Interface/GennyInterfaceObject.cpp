#include "GennyInterfaceObject.h"
#include "GennyInterface.h"
#include "IndexBaron.h"
#include "GennyVST.h"
#include "Genny2612.h"
#include "GennyUi.h"
#include "../resource.h"

GennyInterfaceObject::GennyInterfaceObject(GennyInterfaceObject* parent)
{
	_parent = parent;
	directParent = nullptr;

	if(_parent != nullptr)
	{
		GennyInterfaceObject* previousParent = nullptr;
		while(parent != nullptr)
		{
			previousParent = parent;
			parent = parent->_parent;
		}

		GennyInterface* gennyInterface = (GennyInterface*)previousParent;
		_interface = gennyInterface;
		_vst = gennyInterface->getVSTOwner();
	}

	ContextMenu = nullptr;
}

GennyInterfaceObject::~GennyInterfaceObject(void)
{
}

GennyPatch* GennyInterfaceObject::getPatch(int index)
{
	return (GennyPatch*)_vst->getPatch(index);
}

GennyPatch* GennyInterfaceObject::getCurrentPatch()
{
	return (GennyPatch*)_vst->getCurrentPatch();
}

GennyPatch* GennyInterfaceObject::getCurrentInstrument()
{
	return (GennyPatch*)_vst->getPatch(((GennyPatch*)_vst->getPatch(0))->Instruments[((GennyPatch*)_vst->getPatch(0))->SelectedInstrument]);
}

int GennyInterfaceObject::getPatchIndex(VSTPatch* patch)
{
	return _vst->getPatchIndex(patch);
}

IndexBaron* GennyInterfaceObject::getIndexBaron()
{
	return _vst->getCore()->getIndexBaron();
}

int GennyInterfaceObject::getInstrumentIndex(int index)
{
	//if(getPatch(1)->Instruments[index] >= 0)
	//	return getPatch(1)->Instruments[index];
	return index;
}

GennyInterfaceObject* editingObject;
int editingValue;
int copiedValue = -1;

void GennyInterfaceObject::onMouseUpContext(int tag)
{
	VSTBase* b = getVst()->getBase();
	CFrame* frame = _interface ? _interface->getFrame() : nullptr;
	if (frame == nullptr)
		return;

	GennyPatch* patch0 = static_cast<GennyPatch*>(getVst()->getPatch(0));
	int numParams = GennyPatch::getNumParameters();
	int patchNum = patch0->SelectedInstrument;

	int paramTag = (numParams * patchNum) + tag;
	if (GennyExtParam::isExtParam(tag))
		paramTag = tag;

	int learnedInstrumentParamIndex = paramTag;
	IBIndex* idx = getVst()->getCore()->getIndexBaron()->getIndex(tag);
	if (idx != nullptr && idx->global)
		paramTag = tag;

	std::vector<GennyUi::MenuEntry> entries;

	char nameBuffer[64];
	memset(nameBuffer, 0, 64);
	getVst()->getParameterName(tag, nameBuffer);
	if (strlen(nameBuffer) > 0)
	{
		entries.push_back(GennyUi::MenuEntry(1, std::string("-") + std::string(nameBuffer) + std::string("-"), true));
		entries.push_back(GennyUi::MenuEntry::separatorEntry());
	}

#if BUILD_VST
	entries.push_back(GennyUi::MenuEntry(1, "MIDI Learn..."));
	entries.push_back(GennyUi::MenuEntry(2, "MIDI Forget"));
	entries.push_back(GennyUi::MenuEntry::separatorEntry());
	entries.push_back(GennyUi::MenuEntry(3, "Type Value..."));
	entries.push_back(GennyUi::MenuEntry(4, "Copy Value"));

	if (copiedValue >= 0)
		entries.push_back(GennyUi::MenuEntry(5, "Paste Value"));
#else
	entries.push_back(GennyUi::MenuEntry(3, "Type in value (Integer)..."));
	if(getVst()->noteControlIsAssigned(0, paramTag))
		entries.push_back(GennyUi::MenuEntry(6, "Unlink from Note control 1"));
	else
		entries.push_back(GennyUi::MenuEntry(6, "Link to Note control 1"));
	if (getVst()->noteControlIsAssigned(1, paramTag))
		entries.push_back(GennyUi::MenuEntry(7, "Unlink from Note control 2"));
	else
		entries.push_back(GennyUi::MenuEntry(7, "Link to Note control 2"));
#endif

	int maxVal = 0;
	GennyExtParam* extParam = nullptr;

	if (GennyExtParam::isExtParam(tag))
	{
		extParam = getVst()->getExtParam(tag);
		if (extParam != nullptr)
		{
			maxVal = extParam->rangeMax;
			paramTag = tag;
		}
	}
	else
	{
		if (idx == nullptr)
			return;

		if (idx->getType() == IBType::IB_YMParam)
			maxVal = YM2612Param_getRange(((IBYMParam*)idx)->getParameter());
	}

	auto applyValue = [this, idx, extParam, maxVal](int val)
	{
		if (val < 0)
			val = 0;
		if (val > maxVal && maxVal != 0)
			val = maxVal;

		if (extParam != nullptr)
		{
			getInterface()->valueChangedExt(extParam, (float)val);
			getInterface()->reconnect();
		}
		else
		{
			getVst()->getCurrentPatch()->setFromBaron(idx, val);
			getInterface()->reconnect();
			for (int i = 0; i < 6; i++)
			{
				if (getVst()->getCore()->getChannelPatch(i) == getVst()->getCurrentPatch())
					getVst()->getCore()->setFromBaron(idx, i, val);
			}
		}
	};

	GennyUi::showContextMenu(frame, entries, [this, b, tag, paramTag, idx, extParam, applyValue](int r)
	{
		if (r == 1)
		{
			getInterface()->midiLearn(tag);
			b->MidiLearn(tag, paramTag);
		}
		else if (r == 2)
		{
			getInterface()->midiForget(tag);
			b->MidiForget(tag, paramTag);
		}
		else if (r == 3)
		{
			if (extParam != nullptr)
				editingValue = (int)extParam->get();
			else if (idx != nullptr)
				editingValue = (int)getVst()->getCurrentPatch()->getFromBaron(idx);

			bool ok = false;
			std::string text = GennyUi::promptText("Type Value", std::to_string(editingValue), ok);
			if (ok)
			{
				try
				{
					applyValue(atoi(text.c_str()));
				}
				catch (const std::exception& e)
				{
				}
			}
		}
		else if (r == 4)
		{
			if (extParam != nullptr)
				copiedValue = extParam->get();
			else if (idx != nullptr)
				copiedValue = (int)getVst()->getCurrentPatch()->getFromBaron(idx);
		}
		else if (r == 5)
		{
			if (copiedValue >= 0)
				applyValue(copiedValue);
		}
#if !BUILD_VST
		else if (r == 6)
		{
			if(getVst()->noteControlIsAssigned(0, paramTag))
				getVst()->unassignNoteControl(0, paramTag);
			else
				getVst()->assignNoteControl(0, paramTag);
		}
		else if (r == 7)
		{
			if (getVst()->noteControlIsAssigned(1, paramTag))
				getVst()->unassignNoteControl(1, paramTag);
			else
				getVst()->assignNoteControl(1, paramTag);
		}
#endif
	});
}

void GennyInterfaceObject::onMouseDownContext(int tag)
{

}
