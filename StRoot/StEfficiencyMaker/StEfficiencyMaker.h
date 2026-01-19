#ifndef _StEfficiencyMaker_head
#define _StEfficiencyMaker_head
#include "StMaker.h"
#include "StThreeVectorF.hh"
#include "TString.h"
#include "TVector3.h"
#include "StarClassLibrary/StThreeVectorF.hh"
#include "StarClassLibrary/StThreeVectorD.hh"
#include "TNtuple.h"

#include "StRoot/CentCorrTool/CentCorrTool.h"
#include "StRoot/MeanDcaTool/MeanDcaTool.h"
#include "StRoot/TpcShiftTool/TpcShiftTool.h"
#include "StRoot/StCFMult/StCFMult.h"
#include "StRoot/TriggerTool/TriggerTool.h"
#include "StRoot/VtxShiftTool/VtxShiftTool.h"

class StPicoDst;
class StPicoEvent;
class StPicoTrack;
class StPicoMcTrack;
class StPicoDstMaker;
class TH1F;
class TH2F;
class TEfficiency;
class TProfile;
class TTree;
class TH2D;
class TNtuple;

struct SystematicCuts {
	std::string tag;
	double dca;
	int nHitsFit;
	double nSigmaProton;
	double mass2Low;
	double mass2High;
};

class StEfficiencyMaker : public StMaker {
	public:
		StEfficiencyMaker(const char *name, 
			StPicoDstMaker *picoMaker, 
			const char *outName, 
			const std::string& energy
		);
		virtual ~StEfficiencyMaker();

		virtual Int_t Init();
		virtual Int_t Make();
		virtual void  Clear(Option_t *opt="");
		virtual Int_t Finish();

		int vz_split(double val);

	private:
		StPicoDstMaker *mPicoDstMaker;

		BES2Processing::StCFMult* mtMult;
		BES2Processing::MeanDcaTool* mtDca;
		BES2Processing::CentCorrTool* mtCent;
		BES2Processing::TpcShiftTool* mtShift;
		BES2Processing::TriggerTool* mtTrg;
		BES2Processing::VtxShiftTool* mtVtx;

		std::map<std::string, 
			std::map<int, // centrality bin
			std::map<int, // vz bin
			TEfficiency*>>
		> efficiency_pro;
		std::map<std::string, 
			std::map<int, // centrality bin
			std::map<int, // vz bin
			TEfficiency*>>
		> efficiency_pbar;

		std::vector<SystematicCuts> sysCuts;
		double vzCut;
		double vzCutExt;
		int nCent;
		int nvz;
		double ymax;

		TString mOutputName;
		TFile* mFileOut;

		Int_t nEvents;

		std::string energy;

		ClassDef(StEfficiencyMaker, 1)
};


ClassImp(StEfficiencyMaker)

#endif
