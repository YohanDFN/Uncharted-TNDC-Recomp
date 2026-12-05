#version 450
// C39: FXAA 3.11 Quality arithmetic/search from captured PS 0x749bbec9.
// Keep the captured gather ordering, directional search and subpixel polynomial.
// Native adaptation: interpolated UV, explicit reciprocal frame, fixed quality
// thresholds, C4 bypass and opaque final alpha. No guest shader executes here.
layout(set=0,binding=0) uniform sampler2D g_tLdr;
layout(location=0) in vec2 texcoord;
layout(location=0) out vec4 frag_color0;
layout(push_constant) uniform FxaaParams {
    vec4 params; // sun_scale, rcpFrame.x, rcpFrame.y, reserved
} pc;
void main() {
    if(pc.params.x<=0.0) {
        frag_color0=vec4(textureLod(g_tLdr,texcoord,0.0).rgb,1.0);
        return;
    }
    float _164=texcoord.x;
    float _170=texcoord.y;
    vec4 _179 = textureGatherOffset(g_tLdr, vec2(_164, _170), ivec2(-1), int(3u));
    float _180 = _179.x;
    float _181 = _179.z;
    float _182 = _179.w;
    vec4 _187 = textureGather(g_tLdr, vec2(_164, _170), int(3u));
    float _188 = _187.x;
    float _189 = _187.y;
    float _190 = _187.z;
    vec4 _195 = textureLod(g_tLdr, vec2(_164, _170), 0.0);
    float _199 = _195.w;
    float _212 = max(_181, max(max(_199, max(_188, _180)), _190));
    precise float _215 = _212 - min(_181, min(min(_199, min(_188, _180)), _190));
    precise float _217 = 0.166 * _212;
    bool _220 = _215 >= max(0.0833, _217);
    float _865;
    float _866;
    float _867;
    if (_220)
    {
        vec4 _228 = textureLodOffset(g_tLdr, vec2(_164, _170), 0.0, ivec2(1, -1));
        float _229 = _228.w;
        vec4 _236 = textureLodOffset(g_tLdr, vec2(_164, _170), 0.0, ivec2(-1, 1));
        float _237 = _236.w;
        precise float _238 = _188 + _181;
        precise float _239 = _180 + _190;
        precise float _241 = (-2.0) * _199;
        precise float _242 = _241 + _238;
        precise float _243 = (-2.0) * _199;
        precise float _244 = _243 + _239;
        float _251 = pc.params.y;
        float _252 = pc.params.z;
        precise float _253 = _189 + _229;
        precise float _254 = _237 + _182;
        precise float _255 = _182 + _229;
        precise float _256 = _237 + _189;
        precise float _257 = (-2.0) * _180;
        precise float _258 = _257 + _254;
        precise float _259 = (-2.0) * _181;
        precise float _260 = _259 + _255;
        precise float _261 = (-2.0) * _188;
        precise float _262 = _261 + _256;
        precise float _265 = abs(_260) + abs(_262);
        precise float _266 = (-2.0) * _190;
        precise float _267 = _266 + _253;
        precise float _270 = abs(_267) + abs(_258);
        precise float _273 = 2.0 * abs(_242);
        precise float _274 = _273 + _270;
        precise float _276 = 2.0 * abs(_244);
        precise float _277 = _276 + _265;
        bool _278 = _274 >= _277;
        float _279 = _278 ? _181 : _180;
        float _280 = _278 ? _188 : _190;
        precise float _281 = _279 - _199;
        precise float _282 = _280 - _199;
        bool _285 = abs(_281) >= abs(_282);
        float _286 = _278 ? _251 : 0.0;
        float _287 = _278 ? _252 : _251;
        float _288 = _278 ? 0.0 : _252;
        float _291 = _285 ? (-_287) : _287;
        precise float _293 = 0.5 * _291;
        precise float _294 = _293 + _170;
        float _295 = _278 ? _294 : _170;
        precise float _296 = 0.5 * _291;
        precise float _297 = _296 + _164;
        float _298 = _278 ? _164 : _297;
        precise float _299 = _298 - _286;
        precise float _300 = _295 - _288;
        precise float _301 = _199 + (_285 ? _279 : _280);
        precise float _305 = _295 + _288;
        precise float _307 = 0.25 * max(abs(_281), abs(_282));
        precise float _308 = _286 + _298;
        precise float _321 = _288 + _305;
        precise float _323 = (-0.5) * _301;
        precise float _324 = _323 + textureLod(g_tLdr, vec2(_299, _300), 0.0).w;
        bool _326 = abs(_324) >= _307;
        precise float _329 = (_326 ? _298 : _299) - _286;
        precise float _330 = (_326 ? _295 : _300) - _288;
        precise float _331 = (-0.5) * _301;
        precise float _332 = _331 + textureLod(g_tLdr, vec2(_308, _305), 0.0).w;
        bool _334 = abs(_332) >= _307;
        precise float _337 = 0.5 * _301;
        precise float _339 = _286 + (_334 ? _298 : _308);
        float _340 = _334 ? _305 : _321;
        bool _341 = _220 && (!(_334 && _326));
        float _790;
        float _791;
        float _792;
        float _793;
        float _794;
        float _795;
        if (_341)
        {
            float _350;
            if (_341 && (!_326))
            {
                _350 = textureLod(g_tLdr, vec2(_329, _330), 0.0).w;
            }
            else
            {
                _350 = _324;
            }
            float _359;
            if (_341 && (!_334))
            {
                _359 = textureLod(g_tLdr, vec2(_339, _340), 0.0).w;
            }
            else
            {
                _359 = _332;
            }
            precise float _360 = _350 - _337;
            float _361 = _326 ? _350 : _360;
            precise float _362 = _359 - _337;
            float _363 = _334 ? _359 : _362;
            bool _365 = abs(_361) >= _307;
            bool _367 = abs(_363) >= _307;
            precise float _370 = _340 + _288;
            float _371 = _367 ? _340 : _370;
            precise float _372 = _286 + _339;
            float _373 = _367 ? _339 : _372;
            precise float _374 = _330 - _288;
            float _375 = _365 ? _330 : _374;
            precise float _376 = _329 - _286;
            float _377 = _365 ? _329 : _376;
            bool _378 = _341 && (!(_365 && _367));
            float _784;
            float _785;
            float _786;
            float _787;
            float _788;
            float _789;
            if (_378)
            {
                float _387;
                if (_378 && (!_365))
                {
                    _387 = textureLod(g_tLdr, vec2(_377, _375), 0.0).w;
                }
                else
                {
                    _387 = _361;
                }
                float _396;
                if (_378 && (!_367))
                {
                    _396 = textureLod(g_tLdr, vec2(_373, _371), 0.0).w;
                }
                else
                {
                    _396 = _363;
                }
                precise float _397 = _387 - _337;
                float _398 = _365 ? _387 : _397;
                precise float _399 = _396 - _337;
                float _400 = _367 ? _396 : _399;
                bool _402 = abs(_398) >= _307;
                bool _404 = abs(_400) >= _307;
                precise float _407 = _371 + _288;
                float _408 = _404 ? _371 : _407;
                precise float _409 = _286 + _373;
                float _410 = _404 ? _373 : _409;
                precise float _411 = _375 - _288;
                float _412 = _402 ? _375 : _411;
                precise float _413 = _377 - _286;
                float _414 = _402 ? _377 : _413;
                bool _415 = _378 && (!(_402 && _404));
                float _778;
                float _779;
                float _780;
                float _781;
                float _782;
                float _783;
                if (_415)
                {
                    float _424;
                    if (_415 && (!_402))
                    {
                        _424 = textureLod(g_tLdr, vec2(_414, _412), 0.0).w;
                    }
                    else
                    {
                        _424 = _398;
                    }
                    float _433;
                    if (_415 && (!_404))
                    {
                        _433 = textureLod(g_tLdr, vec2(_410, _408), 0.0).w;
                    }
                    else
                    {
                        _433 = _400;
                    }
                    precise float _434 = _424 - _337;
                    float _435 = _402 ? _424 : _434;
                    precise float _436 = _433 - _337;
                    float _437 = _404 ? _433 : _436;
                    bool _439 = abs(_435) >= _307;
                    bool _441 = abs(_437) >= _307;
                    precise float _444 = _408 + _288;
                    float _445 = _441 ? _408 : _444;
                    precise float _446 = _286 + _410;
                    float _447 = _441 ? _410 : _446;
                    precise float _448 = _412 - _288;
                    float _449 = _439 ? _412 : _448;
                    precise float _450 = _414 - _286;
                    float _451 = _439 ? _414 : _450;
                    bool _452 = _415 && (!(_439 && _441));
                    float _772;
                    float _773;
                    float _774;
                    float _775;
                    float _776;
                    float _777;
                    if (_452)
                    {
                        float _461;
                        if (_452 && (!_439))
                        {
                            _461 = textureLod(g_tLdr, vec2(_451, _449), 0.0).w;
                        }
                        else
                        {
                            _461 = _435;
                        }
                        float _470;
                        if (_452 && (!_441))
                        {
                            _470 = textureLod(g_tLdr, vec2(_447, _445), 0.0).w;
                        }
                        else
                        {
                            _470 = _437;
                        }
                        precise float _471 = _461 - _337;
                        float _472 = _439 ? _461 : _471;
                        precise float _473 = _470 - _337;
                        float _474 = _441 ? _470 : _473;
                        bool _476 = abs(_472) >= _307;
                        bool _478 = abs(_474) >= _307;
                        precise float _482 = _288 * 1.5;
                        precise float _483 = _482 + _445;
                        float _484 = _478 ? _445 : _483;
                        precise float _485 = _286 * 1.5;
                        precise float _486 = _485 + _447;
                        float _487 = _478 ? _447 : _486;
                        precise float _489 = 1.5 * (-_288);
                        precise float _490 = _489 + _449;
                        float _491 = _476 ? _449 : _490;
                        precise float _493 = 1.5 * (-_286);
                        precise float _494 = _493 + _451;
                        float _495 = _476 ? _451 : _494;
                        bool _496 = _452 && (!(_476 && _478));
                        float _766;
                        float _767;
                        float _768;
                        float _769;
                        float _770;
                        float _771;
                        if (_496)
                        {
                            float _505;
                            if (_496 && (!_476))
                            {
                                _505 = textureLod(g_tLdr, vec2(_495, _491), 0.0).w;
                            }
                            else
                            {
                                _505 = _472;
                            }
                            float _514;
                            if (_496 && (!_478))
                            {
                                _514 = textureLod(g_tLdr, vec2(_487, _484), 0.0).w;
                            }
                            else
                            {
                                _514 = _474;
                            }
                            precise float _515 = _505 - _337;
                            float _516 = _476 ? _505 : _515;
                            precise float _517 = _514 - _337;
                            float _518 = _478 ? _514 : _517;
                            bool _520 = abs(_516) >= _307;
                            bool _522 = abs(_518) >= _307;
                            precise float _525 = 2.0 * _288;
                            precise float _526 = _525 + _484;
                            float _527 = _522 ? _484 : _526;
                            precise float _528 = 2.0 * _286;
                            precise float _529 = _528 + _487;
                            float _530 = _522 ? _487 : _529;
                            precise float _531 = (-2.0) * _288;
                            precise float _532 = _531 + _491;
                            float _533 = _520 ? _491 : _532;
                            precise float _534 = (-2.0) * _286;
                            precise float _535 = _534 + _495;
                            float _536 = _520 ? _495 : _535;
                            precise float _537 = 2.0 * _286;
                            precise float _538 = 2.0 * _288;
                            bool _539 = _496 && (!(_520 && _522));
                            float _760;
                            float _761;
                            float _762;
                            float _763;
                            float _764;
                            float _765;
                            if (_539)
                            {
                                float _548;
                                if (_539 && (!_520))
                                {
                                    _548 = textureLod(g_tLdr, vec2(_536, _533), 0.0).w;
                                }
                                else
                                {
                                    _548 = _516;
                                }
                                float _557;
                                if (_539 && (!_522))
                                {
                                    _557 = textureLod(g_tLdr, vec2(_530, _527), 0.0).w;
                                }
                                else
                                {
                                    _557 = _518;
                                }
                                precise float _558 = _548 - _337;
                                float _559 = _520 ? _548 : _558;
                                precise float _560 = _557 - _337;
                                float _561 = _522 ? _557 : _560;
                                bool _563 = abs(_559) >= _307;
                                bool _565 = abs(_561) >= _307;
                                precise float _568 = _527 + _538;
                                float _569 = _565 ? _527 : _568;
                                precise float _570 = _530 + _537;
                                float _571 = _565 ? _530 : _570;
                                precise float _572 = _533 - _538;
                                float _573 = _563 ? _533 : _572;
                                precise float _574 = _536 - _537;
                                float _575 = _563 ? _536 : _574;
                                bool _576 = _539 && (!(_563 && _565));
                                float _754;
                                float _755;
                                float _756;
                                float _757;
                                float _758;
                                float _759;
                                if (_576)
                                {
                                    float _585;
                                    if (_576 && (!_563))
                                    {
                                        _585 = textureLod(g_tLdr, vec2(_575, _573), 0.0).w;
                                    }
                                    else
                                    {
                                        _585 = _559;
                                    }
                                    float _594;
                                    if (_576 && (!_565))
                                    {
                                        _594 = textureLod(g_tLdr, vec2(_571, _569), 0.0).w;
                                    }
                                    else
                                    {
                                        _594 = _561;
                                    }
                                    precise float _595 = _585 - _337;
                                    float _596 = _563 ? _585 : _595;
                                    precise float _597 = _594 - _337;
                                    float _598 = _565 ? _594 : _597;
                                    bool _600 = abs(_596) >= _307;
                                    bool _602 = abs(_598) >= _307;
                                    precise float _605 = _569 + _538;
                                    float _606 = _602 ? _569 : _605;
                                    precise float _607 = _571 + _537;
                                    float _608 = _602 ? _571 : _607;
                                    precise float _609 = _573 - _538;
                                    float _610 = _600 ? _573 : _609;
                                    precise float _611 = _575 - _537;
                                    float _612 = _600 ? _575 : _611;
                                    bool _613 = _576 && (!(_600 && _602));
                                    float _748;
                                    float _749;
                                    float _750;
                                    float _751;
                                    float _752;
                                    float _753;
                                    if (_613)
                                    {
                                        float _622;
                                        if (_613 && (!_600))
                                        {
                                            _622 = textureLod(g_tLdr, vec2(_612, _610), 0.0).w;
                                        }
                                        else
                                        {
                                            _622 = _596;
                                        }
                                        float _631;
                                        if (_613 && (!_602))
                                        {
                                            _631 = textureLod(g_tLdr, vec2(_608, _606), 0.0).w;
                                        }
                                        else
                                        {
                                            _631 = _598;
                                        }
                                        precise float _632 = _622 - _337;
                                        float _633 = _600 ? _622 : _632;
                                        precise float _634 = _631 - _337;
                                        float _635 = _602 ? _631 : _634;
                                        bool _637 = abs(_633) >= _307;
                                        bool _639 = abs(_635) >= _307;
                                        precise float _642 = _606 + _538;
                                        precise float _643 = _610 - _538;
                                        float _644 = _637 ? _610 : _643;
                                        precise float _645 = _608 + _537;
                                        precise float _646 = _612 - _537;
                                        float _647 = _637 ? _612 : _646;
                                        float _648 = _639 ? _608 : _645;
                                        float _649 = _639 ? _606 : _642;
                                        bool _650 = _613 && (!(_637 && _639));
                                        float _742;
                                        float _743;
                                        float _744;
                                        float _745;
                                        float _746;
                                        float _747;
                                        if (_650)
                                        {
                                            float _659;
                                            if (_650 && (!_637))
                                            {
                                                _659 = textureLod(g_tLdr, vec2(_647, _644), 0.0).w;
                                            }
                                            else
                                            {
                                                _659 = _633;
                                            }
                                            float _668;
                                            if (_650 && (!_639))
                                            {
                                                _668 = textureLod(g_tLdr, vec2(_648, _649), 0.0).w;
                                            }
                                            else
                                            {
                                                _668 = _635;
                                            }
                                            precise float _669 = _659 - _337;
                                            float _670 = _637 ? _659 : _669;
                                            precise float _671 = _668 - _337;
                                            float _672 = _639 ? _668 : _671;
                                            bool _674 = abs(_670) >= _307;
                                            bool _676 = abs(_672) >= _307;
                                            precise float _680 = 4.0 * _288;
                                            precise float _681 = _680 + _649;
                                            float _682 = _676 ? _649 : _681;
                                            precise float _683 = 4.0 * _286;
                                            precise float _684 = _683 + _648;
                                            float _685 = _676 ? _648 : _684;
                                            precise float _687 = (-4.0) * _288;
                                            precise float _688 = _687 + _644;
                                            float _689 = _674 ? _644 : _688;
                                            precise float _690 = (-4.0) * _286;
                                            precise float _691 = _690 + _647;
                                            float _692 = _674 ? _647 : _691;
                                            bool _693 = _650 && (!(_674 && _676));
                                            float _736;
                                            float _737;
                                            float _738;
                                            float _739;
                                            float _740;
                                            float _741;
                                            if (_693)
                                            {
                                                float _702;
                                                if (_693 && (!_674))
                                                {
                                                    _702 = textureLod(g_tLdr, vec2(_692, _689), 0.0).w;
                                                }
                                                else
                                                {
                                                    _702 = _670;
                                                }
                                                float _711;
                                                if (_693 && (!_676))
                                                {
                                                    _711 = textureLod(g_tLdr, vec2(_685, _682), 0.0).w;
                                                }
                                                else
                                                {
                                                    _711 = _672;
                                                }
                                                precise float _712 = _711 - _337;
                                                float _713 = _676 ? _711 : _712;
                                                precise float _714 = _702 - _337;
                                                bool _716 = abs(_713) < _307;
                                                float _717 = _674 ? _702 : _714;
                                                precise float _719 = _286 * 8.0;
                                                precise float _720 = _719 + _685;
                                                bool _722 = abs(_717) >= _307;
                                                precise float _724 = 8.0 * (-_286);
                                                precise float _725 = _724 + _692;
                                                precise float _728 = 8.0 * (-_288);
                                                precise float _729 = _728 + _689;
                                                precise float _732 = 8.0 * _288;
                                                float _735;
                                                if (_693 && _716)
                                                {
                                                    precise float _734 = _682 + _732;
                                                    _735 = _734;
                                                }
                                                else
                                                {
                                                    _735 = _682;
                                                }
                                                _736 = _722 ? _692 : _725;
                                                _737 = _722 ? _689 : _729;
                                                _738 = _716 ? _720 : _685;
                                                _739 = _735;
                                                _740 = _717;
                                                _741 = _713;
                                            }
                                            else
                                            {
                                                _736 = _692;
                                                _737 = _689;
                                                _738 = _685;
                                                _739 = _682;
                                                _740 = _670;
                                                _741 = _672;
                                            }
                                            _742 = _736;
                                            _743 = _737;
                                            _744 = _738;
                                            _745 = _739;
                                            _746 = _740;
                                            _747 = _741;
                                        }
                                        else
                                        {
                                            _742 = _647;
                                            _743 = _644;
                                            _744 = _648;
                                            _745 = _649;
                                            _746 = _633;
                                            _747 = _635;
                                        }
                                        _748 = _742;
                                        _749 = _743;
                                        _750 = _744;
                                        _751 = _745;
                                        _752 = _746;
                                        _753 = _747;
                                    }
                                    else
                                    {
                                        _748 = _612;
                                        _749 = _610;
                                        _750 = _608;
                                        _751 = _606;
                                        _752 = _596;
                                        _753 = _598;
                                    }
                                    _754 = _748;
                                    _755 = _749;
                                    _756 = _750;
                                    _757 = _751;
                                    _758 = _752;
                                    _759 = _753;
                                }
                                else
                                {
                                    _754 = _575;
                                    _755 = _573;
                                    _756 = _571;
                                    _757 = _569;
                                    _758 = _559;
                                    _759 = _561;
                                }
                                _760 = _754;
                                _761 = _755;
                                _762 = _756;
                                _763 = _757;
                                _764 = _758;
                                _765 = _759;
                            }
                            else
                            {
                                _760 = _536;
                                _761 = _533;
                                _762 = _530;
                                _763 = _527;
                                _764 = _516;
                                _765 = _518;
                            }
                            _766 = _760;
                            _767 = _761;
                            _768 = _762;
                            _769 = _763;
                            _770 = _764;
                            _771 = _765;
                        }
                        else
                        {
                            _766 = _495;
                            _767 = _491;
                            _768 = _487;
                            _769 = _484;
                            _770 = _472;
                            _771 = _474;
                        }
                        _772 = _766;
                        _773 = _767;
                        _774 = _768;
                        _775 = _769;
                        _776 = _770;
                        _777 = _771;
                    }
                    else
                    {
                        _772 = _451;
                        _773 = _449;
                        _774 = _447;
                        _775 = _445;
                        _776 = _435;
                        _777 = _437;
                    }
                    _778 = _772;
                    _779 = _773;
                    _780 = _774;
                    _781 = _775;
                    _782 = _776;
                    _783 = _777;
                }
                else
                {
                    _778 = _414;
                    _779 = _412;
                    _780 = _410;
                    _781 = _408;
                    _782 = _398;
                    _783 = _400;
                }
                _784 = _778;
                _785 = _779;
                _786 = _780;
                _787 = _781;
                _788 = _782;
                _789 = _783;
            }
            else
            {
                _784 = _377;
                _785 = _375;
                _786 = _373;
                _787 = _371;
                _788 = _361;
                _789 = _363;
            }
            _790 = _784;
            _791 = _785;
            _792 = _786;
            _793 = _787;
            _794 = _788;
            _795 = _789;
        }
        else
        {
            _790 = _329;
            _791 = _330;
            _792 = _339;
            _793 = _340;
            _794 = _324;
            _795 = _332;
        }
        precise float _796 = _238 + _239;
        precise float _797 = _253 + _254;
        precise float _798 = 2.0 * _796;
        precise float _799 = _798 + _797;
        precise float _802 = 0.083333335816860198974609375 * _799;
        precise float _803 = _802 + (-_199);
        precise float _806 = _164 - _790;
        precise float _807 = _170 - _791;
        precise float _808 = _792 - _164;
        precise float _809 = _793 - _170;
        precise float _812 = abs(_803) * (1.0 / _215);
        float _813 = clamp(_812, 0.0, 1.0);
        float _814 = _278 ? _806 : _807;
        float _815 = _278 ? _808 : _809;
        precise float _818 = _813 * _813;
        bool _822 = _814 < _815;
        precise float _823 = _818 * fma(-2.0, _813, 3.0);
        precise float _825 = _814 + _815;
        uint _828 = floatBitsToUint((_199 < _337) ? 1.4012984643248170709237295832899e-45 : 0.0);
        precise float _833 = 0.75 * _823;
        precise float _834 = (1.0 / (-_825)) * min(_814, _815);
        precise float _835 = _834 + 0.5;
        precise float _847 = _833 * _823;
        float _849 = max((((floatBitsToUint((0.0 > _795) ? 1.4012984643248170709237295832899e-45 : 0.0) != _828) && (!_822)) || ((floatBitsToUint((0.0 > _794) ? 1.4012984643248170709237295832899e-45 : 0.0) != _828) && _822)) ? _835 : 0.0, _847);
        precise float _850 = _291 * _849;
        precise float _851 = _850 + _164;
        precise float _852 = _291 * _849;
        precise float _853 = _852 + _170;
        vec4 _861 = textureLod(g_tLdr, vec2(_278 ? _164 : _851, (_274 >= _277) ? _853 : _170), 0.0);
        _865 = _861.x;
        _866 = _861.y;
        _867 = _861.z;
    }
    else
    {
        _865 = _195.x;
        _866 = _195.y;
        _867 = _195.z;
    }
    frag_color0.x = _865;
    frag_color0.y = _866;
    frag_color0.z = _867;
    frag_color0.w = 1.0;
}

