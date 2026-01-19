#include "StEfficiencyMaker.h"

#include <TMath.h>

#include <algorithm>
#include <fstream>
#include <vector>
#include <string>
#include <map>

#include "StBTofUtil/tofPathLength.hh"
#include "StPicoDstMaker/StPicoDstMaker.h"
#include "StPicoEvent/StPicoBTofPidTraits.h"
#include "StPicoEvent/StPicoDst.h"
#include "StPicoEvent/StPicoEpdHit.h"
#include "StPicoEvent/StPicoEvent.h"
#include "StPicoEvent/StPicoTrack.h"
#include "StPicoEvent/StPicoPhysicalHelix.h"
#include "StPicoEvent/StPicoMcTrack.h"
#include "StPicoEvent/StPicoMcVertex.h"
#include "StThreeVectorF.hh"
#include "StLorentzVector.hh"
#include "Stiostream.h"
#include "TEfficiency.h"
#include "TFile.h"
#include "TH1D.h"
#include "TH2D.h"
#include "TEfficiency.h"
#include "TProfile.h"
#include "TRandom.h"
#include "TTree.h"
#include "phys_constants.h"

#include "StRoot/CentCorrTool/CentCorrTool.h"
#include "StRoot/MeanDcaTool/MeanDcaTool.h"
#include "StRoot/TpcShiftTool/TpcShiftTool.h"
#include "StRoot/TriggerTool/TriggerTool.h"
#include "StRoot/StCFMult/StCFMult.h"
#include "StRoot/VtxShiftTool/VtxShiftTool.h"

StEfficiencyMaker::StEfficiencyMaker(
	const char* name, 
	StPicoDstMaker* picoMaker,
    const char* outName,
	const std::string& energy
) : StMaker(name) {
	mOutputName = outName;
	mPicoDstMaker = picoMaker;
	this->energy = energy;
	nvz = 5;
	nCent = 24;
	nEvents = 0;
}

StEfficiencyMaker::~StEfficiencyMaker() {}

Int_t StEfficiencyMaker::Init() {
  	mFileOut = new TFile(mOutputName, "recreate");

	// initialize costume modules
	mtDca = new BES2Processing::MeanDcaTool();
	mtCent = new BES2Processing::CentCorrTool();
	mtMult = new BES2Processing::StCFMult(energy == "27");
	mtShift = new BES2Processing::TpcShiftTool(energy);
	mtTrg = new BES2Processing::TriggerTool(energy);
	mtVtx = new BES2Processing::VtxShiftTool(energy);

	// mean dca tool setup
	mtDca->ReadParams(energy);

	// centrality tool
	mtCent->InitParams(energy);

	// Multiplicity and shift tool
	mtShift->Init();
	mtMult->ImportShiftTool(mtShift);

	// tag, dca, nHitsFit, nSigmaProton, mass2Low, mass2High
	if (energy == "27") {
		sysCuts = {
			{"default", 1.0, 15, 2, 0.6, 1.2},
			{"dca0p8", 0.8, 15, 2, 0.6, 1.2},
			{"dca0p9", 0.9, 15, 2, 0.6, 1.2},
			{"dca1p1", 1.1, 15, 2, 0.6, 1.2},
			{"dca1p2", 1.2, 15, 2, 0.6, 1.2},
			{"nhit12", 1.0, 12, 2, 0.6, 1.2},
			{"nhit17", 1.0, 17, 2, 0.6, 1.2}
		};
		vzCut = 27;
		nvz = 3;
	} else {
		sysCuts = {
			{"default", 1.0, 20, 2, 0.6, 1.2},
			{"dca0p8", 0.8, 20, 2, 0.6, 1.2},
			{"dca0p9", 0.9, 20, 2, 0.6, 1.2},
			{"dca1p1", 1.1, 20, 2, 0.6, 1.2},
			{"dca1p2", 1.2, 20, 2, 0.6, 1.2},
			{"nhit15", 1.0, 15, 2, 0.6, 1.2},
			{"nhit18", 1.0, 18, 2, 0.6, 1.2},
			{"nhit22", 1.0, 22, 2, 0.6, 1.2},
			{"nhit25", 1.0, 25, 2, 0.6, 1.2}
		};
		vzCut = 50;
		nvz = 5;
	}

	// set vz cut for extended rapidity (y0p6)
	std::map<std::string, double> vzMapExt = {
		{"7", 20},
		{"9", 30},
		{"11", 30},
		{"14", 40},
		{"17", 40},
		{"19", 40},
		{"27", 27}
	};
	auto it = vzMapExt.find(energy);
	if (it != vzMapExt.end()) {
		vzCutExt = it->second;
	} else {
		vzCutExt = vzCut;
		std::cout << "[WARNING] - DstMaker: Energy tag [" << energy << "] not found!" << std::endl;
	}

	// init TEfficiency here
	for (const auto& cut : sysCuts) {
		for (int icent=0; icent<nCent; icent++) {
			for (int ivz=0; ivz<nvz; ivz++) {
				std::string effNamePro =  
				"EffPro_cent" + std::to_string(icent) + 
				"_vz" + std::to_string(ivz) + 
				"_" + cut.tag;
				efficiency_pro[cut.tag][icent][ivz] = new TEfficiency(
					effNamePro.c_str(),
					";y;p_{T} (GeV/c);Efficiency",
					30, -1.5, 1.5, 
					21, 0.0, 2.1
				);
				std::string effNamePbar =  
				"EffPbar_cent" + std::to_string(icent) + 
				"_vz" + std::to_string(ivz) + 
				"_" + cut.tag;
				efficiency_pbar[cut.tag][icent][ivz] = new TEfficiency(
					effNamePbar.c_str(),
					";y;p_{T} (GeV/c);Efficiency",
					30, -1.5, 1.5, 
					21, 0.0, 2.1
				);
			}
		}
	}

	return kStOK;
}

//---------------------------------------------------------
Int_t StEfficiencyMaker::Finish() {
	std::cout << "[LOG] Number of events: " << nEvents << ".\n";
	mFileOut->cd();
	for (const auto& cut : sysCuts) {
		for (int icent=0; icent<nCent; icent++) {
			for (int ivz=0; ivz<nvz; ivz++) {
				efficiency_pro[cut.tag][icent][ivz]->Write();
				efficiency_pbar[cut.tag][icent][ivz]->Write();
			}
		}
	}
	mFileOut->Close();
	std::cout << "[LOG] This is the end of this job.\n";
	return kStOK;
}

void StEfficiencyMaker::Clear(Option_t* opt) {}

//---------------------------------------------------------------
Int_t StEfficiencyMaker::Make() {
	if (!mPicoDstMaker) {
		LOG_WARN << " No PicoDstMaker! Skip! " << endm;
		return kStWarn;
	}

	auto mPicoDst = mPicoDstMaker->picoDst();
	if (!mPicoDst) {
		LOG_WARN << " No PicoDst! Skip! " << endm;
		return kStWarn;
	}

	if (!mPicoDst) {
		return kStOK;
	}

	// Load event
	auto event = (StPicoEvent*)mPicoDst->event();
	if (!event) {
		cerr << "Error opening picoDst Event, skip!" << endl;
		return kStOK;
	}
	Int_t runId = event->runId();
	nEvents += 1;

	// Vertex Cut
	TVector3 pVtx = event->primaryVertex();
	Float_t vx = event->primaryVertex().X();
	Float_t vy = event->primaryVertex().Y();
	Float_t vz = event->primaryVertex().Z();

	if (fabs(vx) < 1.e-5 && 
		fabs(vy) < 1.e-5 &&
		fabs(vz) < 1.e-5) {
		return kStOK;
	}

	// wide vertex cut -> tight cut now
	if (fabs(vz) > vzCut) { return kStOK; }
	auto vr = mtVtx->GetShiftedVr(vx, vy);
	auto vzBin = vz_split(vz);
	if (vr > 1) { return kStOK; }

	// check trigger ID
	Int_t trgid = mtTrg->GetTriggerID(event);
	if (trgid < 0) { return kStOK; }

	// centrality
	mtMult->make(mPicoDst);
	Int_t refMult = mtMult->mRefMult;
	Int_t tofMult = mtMult->mTofMult;
	Int_t nTofMatch = mtMult->mNTofMatch;
	Int_t nTofBeta = mtMult->mNTofBeta;
	Int_t refMult4 = mtMult->mRefMult4;

	Int_t refMult3X = mtMult->mRefMult3X;// this will be RefMult3 for 27 GeV (implemented in StCFMult)
	refMult3X = mtCent->GetCorrectedRefMult3(
		refMult3X, refMult, tofMult, nTofMatch, nTofBeta,
		vz, refMult4
	);

	if (refMult3X < 0) { return kStOK; } // pile up events: -1

	int centX = mtCent->GetCentralityClass24(refMult3X);
	if (centX < 0) { return kStOk; }

	// check DCA
	if (!mtDca->Make(mPicoDst)) { return kStOK; }
	if (mtDca->IsBadMeanDcaZEvent(mPicoDst) || mtDca->IsBadMeanDcaXYEvent(mPicoDst)) {
		return kStOK;
	}

	// track loop start
	Int_t nTracks = mPicoDst->numberOfTracks();
	const Float_t mField = event->bField();
	for (Int_t i = 0; i < nTracks; i++){
		StPicoTrack *mPicoTrack = mPicoDst->track(i);
		if (!mPicoTrack) { continue; }
		if (!mPicoTrack->isPrimary()){ continue; }
		TVector3 momentum = mPicoTrack->pMom();
		StPicoPhysicalHelix helix = mPicoTrack->helix(mField);
		Double_t dca = fabs(helix.geometricSignedDistance(pVtx));
		if (dca > 1.2){ continue; }
		Float_t nHitsFit = mPicoTrack->nHitsFit();
		Float_t nHitsMax = mPicoTrack->nHitsMax();
		Float_t nHitsDedx = mPicoTrack->nHitsDedx();

		if (nHitsDedx < 5) { continue; }
		if (nHitsFit <= 12){ continue; }
		if ((nHitsFit / nHitsMax) < 0.52){ continue; }

		Float_t q = mPicoTrack->charge();
		bool possitive = q > 0;
		Float_t pz = momentum.Z();
		Float_t pt = momentum.Perp();
		Float_t pcm = momentum.Mag();
		Float_t eta = momentum.PseudoRapidity();
		if (pt <= 0.4 || pt >= 2){ continue; }

		Float_t EP = sqrt(pcm * pcm + 0.938272 * 0.938272);
		Float_t YP = TMath::Log((EP + pz) / (EP - pz)) * 0.5;
		if (fabs(YP) >= 0.6) { continue; }
		else if (fabs(YP) >= 0.5 && fabs(vz) > vzCutExt) { continue; }

		double nSigProton = mPicoTrack->nSigmaProton();
		nSigProton -= mtShift->GetShift(runId, pt, eta);
		if (fabs(nSigProton) > 2.0){ continue; } // for nSigma, we only check default cut

		// with bTOF
        Int_t tofId = mPicoTrack->bTofPidTraitsIndex();
        Int_t btofMatchFlag = 0;
        Double_t beta = -1.0;
        Double_t btofYLocal = -999.0;
        if (tofId >= 0) {
            StPicoBTofPidTraits* tofPid = mPicoDst->btofPidTraits(tofId);
            btofMatchFlag = tofPid->btofMatchFlag();
            if (tofPid) {
                beta = tofPid->btofBeta();
                btofYLocal = tofPid->btofYLocal();
                if (beta < 1e-4) { // recalculate time of flight
                    Double_t tof = tofPid->btof();
                    TVector3 btofHitPos = tofPid->btofHitPos();
                    const StThreeVectorF* btofHitsPosSt = new StThreeVectorF(
                        btofHitPos.X(), btofHitPos.Y(), btofHitPos.Z()
                    );
                    const StThreeVectorF* vtxPosSt = new StThreeVectorF(
                        vx, vy, vz
                    );
                    Double_t L = tofPathLength(vtxPosSt, btofHitsPosSt, helix.curvature());
                    beta = tof > 0 ? L / (tof * (C_C_LIGHT/1.e9)) : std::numeric_limits<Float_t>::quiet_NaN(); // note: quiet nan will never pass > N or < N
                }
            }
        }
        bool acc = btofMatchFlag > 0 && beta > 0 && fabs(btofYLocal) < 1.8;

		// check the track quality
		for (const auto& cut : sysCuts) {
			bool goodTpc = true; // note: nSigma cut already applied
			if (dca > cut.dca) { goodTpc = false; }
			if (nHitsFit <= cut.nHitsFit) { goodTpc = false; }
			if (!goodTpc) { continue; }
			if (possitive) {
				efficiency_pro[cut.tag][centX][vzBin]->Fill(acc, YP, pt);
			}
			else {
				efficiency_pbar[cut.tag][centX][vzBin]->Fill(acc, YP, pt);
			}
		}
	}

	return kStOK;
}

int StEfficiencyMaker::vz_split(double val) {
	if (energy == "27") {
		if (-27 < val && val < -10) {
			return 0;
		} else if (-10 < val && val < 10) {
			return 1;
		} else if (10 < val && val < 27) {
			return 2;
		} else {
			return -1;
		}
	} else {
		if (-30 < val && val < -10) {
			return 0;
		} else if (-10 < val && val < 10) {
			return 1;
		} else if (10 < val && val < 30) {
			return 2;
		} else if (-50 < val && val < -30) {
			return 3;
		} else if (30 < val && val < 50) {
			return 4;
		} else {
			return -1;
		}
	}
}