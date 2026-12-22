/*
    This file is part of Equalizer APO, a system-wide equalizer.
    Copyright (C) 2017  Alexander Walch

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#include "stdafx.h"
#include "VolumeController.h"
#include <mmdeviceapi.h>

#include <wrl/client.h>

VolumeController::VolumeController()
{
	const HRESULT coHr = CoInitialize(NULL);
	_comInitialized = coHr == S_OK || coHr == S_FALSE;
	if (!_comInitialized && coHr != RPC_E_CHANGED_MODE)
		return;

	Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
	if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&enumerator))) || !enumerator)
		return;

	Microsoft::WRL::ComPtr<IMMDevice> device;
	if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device)) || !device)
		return;

	Microsoft::WRL::ComPtr<IAudioEndpointVolume> endpoint;
	if (FAILED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, NULL,
		reinterpret_cast<void**>(endpoint.GetAddressOf()))) || !endpoint)
		return;

	float increment;
	if (SUCCEEDED(endpoint->GetVolumeRange(&_minVol, &_maxVol, &increment)))
		_endpointVolume = endpoint.Detach();
}

VolumeController::~VolumeController()
{
	if (_endpointVolume)
		_endpointVolume->Release();
	if (_comInitialized)
		CoUninitialize();
}

HRESULT VolumeController::getVolume(float& currentVolume)
{
	if (!_endpointVolume) return E_FAIL;
	HRESULT res = _endpointVolume->GetMasterVolumeLevel(&currentVolume);
	return res;
}

HRESULT VolumeController::setVolume(float volume)
{
	if (!_endpointVolume) return E_FAIL;
	volume = fmin(volume, _maxVol);
	volume = fmax(volume, _minVol);
	return _endpointVolume->SetMasterVolumeLevel(volume, NULL);
}
