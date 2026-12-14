//
// Created by romain on 11/05/2026.
//
#include <string>
#include <vagabond/utils/Eigen/Core>

#include <gemmi/cifdoc.hpp>
#include <vagabond/core/rotamers/RotamerModifier.h>
#include <vagabond/core/rotamers/RotamerAllowed.h>
#include <vagabond/core/rotamers/RotamerAnalysis.h>
#include "vagabond/utils/AcquireCoord.h"

#include <vagabond/core/engine/Task.h>
#include <vagabond/core/BondCalculator.h>
#include <vagabond/core/BondSequenceHandler.h>
#include <vagabond/core/LocalMotion.h>
#include <vagabond/core/Instance.h>
#include <vagabond/core/Entity.h>
#include <vagabond/core/TorsionBasis.h>
#include <vagabond/core/Result.h>
#include <vagabond/core/engine/CoordManager.h>
#include <vagabond/core/rotamers/Rotamers.h>
#include <vagabond/core/Parameter.h>
#include <vagabond/core/AtomPosMap.h>

#include <random>
#include "RotamerBouquet.h"

#include "RotamerProxMatrix.h"

RotamerModifier::RotamerModifier(Instance *instMain, Instance *instSec, std::string &mainChain, std::string &secChain)
: _instMain(instMain), _instSec(instSec), _mainChain(mainChain), _secChain(secChain)
{
    setup();
}

void RotamerModifier::setup()
{
    _instMain->load();
    _instSec->load();
    prepareResources();
    prepareMemory();
    unifiedTorsionFetcher();
    _lib = new RotamerLibrary;
    _bouquet = new Bouquet;
    generateRotamerMapPosition();
    makePlan();
    proximityMatrix();
    rotModel();
}
RotamerModifier::~RotamerModifier()
{
}

void RotamerModifier::submitJob(float weight)
{
    BaseTask *first_hook = nullptr; // Initialize first hook
    CalcTask *final_hook = nullptr; // Initialize final hook

    CalcTask *calc_hook = nullptr;                           // Initialize calc hook
    Task<BondSequence *, void *> *let_sequence_go = nullptr; // Initialize let_sequence_go

    BondCalculator *const &calculator = _resources.calculator; // Gets the calculator
    BondSequenceHandler *sequences = _resources.sequences;     // Gets the sequences

    /* this final task returns the result to the pool to collect later */
    Task<Result, void *> *submit_result = calculator->actOfSubmission(0);  // Submits the result
    Flag::Calc calc = Flag::Calc(Flag::DoTorsions /*|Flag::DoSuperpose*/); // Sets calculation flags

    sequences->calculate(calc, {weight}, &first_hook, &final_hook); // Calculates sequences

    BondSequence *firstSequence = sequences->sequence();  // Gets the first sequence
    Flag::Extract gets = Flag::Extract(Flag::AtomVector); // Sets extraction flags

    let_sequence_go = sequences->extract(gets, submit_result, final_hook); // Extracts data
    _resources.tasks->addTask(first_hook);                                 // Adds task to the task list
}

float RotamerModifier::submitJobAndRetrieve(float weight, parameter a)
{
    _mode = a;
    submitJob(weight);
    Result *r = _resources.calculator->acquireObject();
    if (_mode == Map)
    {
        AtomPosList list = r->apl;
        for (auto const &atomWithPos : list)
        {
            if (weight <= _lib->_allRotamers[atomWithPos.atom->code()].size() - 1)
            {
                ResidueId resID{atomWithPos.atom->residueId().as_string() + atomWithPos.atom->chain()};
                _resBouquet[resID][atomWithPos.atom].push_back(atomWithPos.wp.ave);
            }
        }
        r->destroy();
        return weight;
    }
    r->transplantPositions(false);
    r->destroy();
    return weight;
}

void RotamerModifier::move(float weight, parameter xy)
{
    Result *r = new Result;
    glm::mat4x4 transformation = glm::mat4x4(1.0f);
    glm::vec3 translation{0.f, 0.f, 0.f};
    if (xy == MoveX && weight != _memoryX)
    {
        translation.y = weight - _memoryX;
        transformation = glm::translate(transformation, translation);
        _memoryX = weight;
        r->aps = _bouquet->move(transformation, _secChain);
        r->transplantPositions(false);
        r->destroy();
    }
    if (xy == MoveY && weight != _memoryY)
    {
        translation.z = weight - _memoryY;
        transformation = glm::translate(transformation, translation);
        _memoryY = weight;
        r->aps = _bouquet->move(transformation, _secChain);
        r->transplantPositions(false);
        r->destroy();
    }
}

void RotamerModifier::moveDirection(const glm::vec3 &direction, float distance)
{
    float len = glm::length(direction);
    glm::vec3 translation = (direction / len) * distance;
    glm::mat4x4 transformation = glm::translate(glm::mat4x4(1.0f), translation);
    Result *r = new Result;
    r->aps = _bouquet->move(transformation, _secChain);
    r->transplantPositions(false);
    r->destroy();
}

void RotamerModifier::analysisPipeline(int timePoints, std::vector<glm::vec3> startPos, int iterations)
{
    RotamerAnalysis::analysisPipeline(*this, timePoints, startPos, iterations);
}

glm::vec3 RotamerModifier::analysisTest(int timePoints, std::vector<glm::vec3> startPos, int willIterate, bool path)
{
    return RotamerAnalysis::analysisTest(*this, timePoints, startPos, willIterate, path);
}

// analysisTest body moved to RotamerAnalysis.cpp

// FirstRotamerMatrices, AllowedRotamerMatrices, newMatrix moved to RotamerAllowed.cpp

// minimumClashes and newStartPos moved to RotamerAnalysis.cpp

void RotamerModifier::prepareMemory()
{
    for (int idx = 0; idx <= _params.size() - 1; idx++)
    {
        if (_params[idx]->isTorsion())
        {
            BondTorsion *torsion = dynamic_cast<BondTorsion *>(_params[idx]);
            Rot = new RotamerMap;
            if (!_params[idx]->coversMainChain())
            {
                Rot->initialAngle = torsion->refinedAngle();
                Rot->RotamerValue = 0;
                Rot->loaded = true;
                _RotMem[idx] = *Rot;
            }
        }
    }
}

void RotamerModifier::prepareResources()
{
    const int threads = 1;
    _resources.allocateMinimum(threads);
    // set up per-bond/atom calculation
    _group = _instMain->currentAtoms();
    _group->add(_instSec->currentAtoms());
    _group->recalculate();
    std::vector<AtomGroup *> subsets = _group->connectedGroups();
    for (AtomGroup *subset : subsets)
    {
        Atom *anchor = subset->chosenAnchor();
        _resources.sequences->addAnchorExtension(anchor);
    }
    _resources.sequences->setIgnoreHydrogens(true);
    _resources.sequences->setup();
    _resources.sequences->prepareSequences();
    _params =
        _resources.sequences->torsionBasis()->parameters();
}

void RotamerModifier::saveStructure(std::string const &name)
{
    AtomGroup *group = _instance->currentAtoms();
    group->writeToFile(name);
}

void RotamerModifier::unifiedTorsionFetcher()
{
    CoordManager *coordManager = _resources.sequences->manager();
    auto sideChainPlusX = [this](const Coord::Get &get, const int &idx)
    {
        if (_params[idx]->isTorsion())
        {
            BondTorsion *torsion = dynamic_cast<BondTorsion *>(_params[idx]);
            if (!_params[idx]->coversMainChain())
            {
                float initialTorsion = torsion->refinedAngle();
                std::string resName = _params[idx]->owningAtom()->code();
                if (torsion->shortDesc().substr(0, 3) == "chi")
                {
                    int rotamerNumber = 0;
                    if (_mode == Reset)
                    {
                        _RotMem[idx].RotamerValue = 0;
                        _RotMem[idx].loaded = true;
                        return _RotMem[idx].initialAngle - initialTorsion;
                    }
                    if (_mode == Map)
                    {
                        rotamerNumber = get(0);
                        if (rotamerNumber < 0 || rotamerNumber >= _lib->_allRotamers[resName].size())
                        {
                            return 0.f;
                        }
                        Rotamer const &rota = _lib->_allRotamers[resName][rotamerNumber];
                        if (torsion->shortDesc()[3] - '0' > rota.chi.size())
                            return 0.f;
                        float targetTorsion = rota.chi[torsion->shortDesc()[3] - '1'];
                        return targetTorsion - initialTorsion;
                    }
                }
            }
        }
        return 0.f;
    };
    coordManager->setTorsionFetcher(sideChainPlusX);
}

void RotamerModifier::generateRotamerMapPosition()
{
    if (_map == false)
    {
        for (int x = -1; x <= 34; x++)
        {
            submitJobAndRetrieve(x, Map);
        }
        _bouquet->storeRotamers(_resBouquet);
        _bouquet->collisionUpdate();
        _resBouquet.clear();
    }
}

std::vector<glm::vec3> RotamerModifier::axisForChain(std::string const &chainName)
{
    return _bouquet->axis(chainName);
}

void RotamerModifier::makePlan()
/* Plan:
 * - take the reference helix (the one that will stay static)
 * - generate a plan perpendicular to this helix axis
 * - create two vectors that will enable movement of the moving helix
 */
{
    std::cout << "Number of atom in AtomGroup: " << _group->size() << " and number of atoms in Bouquet: " << _bouquet->numAtom() << std::endl;
    std::vector<glm::vec3> axisTemp = axisForChain(_mainChain);
    _axisMain = (axisTemp[1] - axisTemp[0]);
    std::vector<glm::vec3> axisTemp2 = axisForChain(_secChain);
    _axisSecondary = (axisTemp2[1] - axisTemp2[0]);
    _normal = glm::normalize(_axisMain); //_normal == axis of the A chain
    _y = glm::normalize(cross(_normal, (axisTemp2[0] + axisTemp2[1]) / glm::vec3(2.f) - (axisTemp[0] + axisTemp[1]) / glm::vec3(2.f)));
    _z = glm::normalize(cross(_normal, _y));
    if (_referential == false) // Rotating the helices to be aligned with the main referential
    {
        glm::mat3x3 R{_normal, _y, _z};
        R = glm::inverse(R);
        glm::mat4x4 const R4 = glm::mat4(R);
        glm::mat4x4 T = glm::translate(glm::mat4(1.0f), -axisTemp[0]);
        _transform = R4 * T;
        //         _instMain->currentAtoms()->do_op([transform](Atom *atom)
        //         {
        //             updatingAtomGroupPositions(transform, atom);
        //         });
        //         _instSec->currentAtoms()->do_op([transform](Atom *atom)
        // {
        //     updatingAtomGroupPositions(transform, atom);
        // });
        _bouquet->moveNoMap(_transform);

        _y = R * _y;
        _z = -(R * _z);
        _normal = R * _normal;
        _axisMain = R * _axisMain;
        _axisSecondary = R * _axisSecondary;
        _referential = true;
        Result *r = new Result;
        r->aps = _bouquet->extractForGUI();
        r->transplantPositions();
        r->destroy();
        _map = true;
    }
}

void RotamerModifier::updatingAtomGroupPositions(glm::mat4x4 const &transformationMat, Atom *atom)
{
    if (atom != nullptr)
        atom->setDerivedPosition(glm::vec3(transformationMat * glm::vec4(atom->derivedPosition(), 1.0f)));
}
std::vector<glm::vec3> RotamerModifier::drawChainAxis()
{
    std::vector<glm::vec3> points = _bouquet->axis(_mainChain);
    std::vector<glm::vec3> points2 = _bouquet->axis(_secChain);
    points.push_back(points2[0]);
    points.push_back(points2[1]);
    return points;
}
std::vector<glm::vec3> RotamerModifier::drawAxis()
{
    return {_normal, _y, _z};
}

std::vector<glm::vec3> RotamerModifier::RandStartPos(int const &numberPos)
{
    std::vector<glm::vec3> pos{};
    for (int x = 0; x < numberPos; x++)
    {
        glm::vec3 newVec{};
        newVec.x = RandGen(-1000, 1000);
        newVec.y = RandGen(0, 1000);
        newVec.z = RandGen(-1000, 1000);
        pos.push_back(glm::normalize(newVec) * glm::vec3(10));
        std::cout << newVec << std::endl;
    }
    return pos;
}

int RotamerModifier::RandGen(int min, int max)
{
    std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dis(min, max);
    const int random_number = dis(gen);
    return random_number;
}

std::map<std::string, Eigen::MatrixXf> RotamerModifier::proximityMatrix()
{
    RotMatrix *rotMat = new RotMatrix(_lib->_allRotamers);
    _proximityMatrices = rotMat->getPossibleRotamers(false);
    std::map<std::string, Eigen::MatrixXf> tempProxMatrices = rotMat->getPossibleRotamers(true);
    for (auto [bouquet, matrix] : tempProxMatrices)
        for (int counter{0}; counter < matrix.outerSize(); counter++)
        {
            Eigen::MatrixXf modified = matrix;
            const float threshold = static_cast<float>(matrix.outerSize() - counter);
            for (int i = 0; i < modified.rows(); i++)
                for (int j = 0; j < modified.cols(); j++)
                    modified(i, j) = (modified(i, j) <= threshold) ? 1.0f : 0.0f;
            _proximityMatricesTop[bouquet].emplace_back(modified);
        }
    // _proximityMatrices = rotMat->returnMatrices();
    return _proximityMatrices;
}

// Accessor implementations (need full Instance definition)
Bouquet &RotamerModifier::bouquet()
{
    return *_bouquet;
}
std::string RotamerModifier::mainChainName() const
{
    return _mainChain;
}
std::string RotamerModifier::secChainName() const
{
    return _secChain;
}
std::string RotamerModifier::entityId() const
{
    return _instMain->entity_id();
}
glm::mat4x4 RotamerModifier::transform() const
{
    return _transform;
}
std::map<std::string, Eigen::MatrixXf> &RotamerModifier::proximityMatrices()
{
    return _proximityMatrices;
}
std::map<std::string, std::vector<Eigen::MatrixXf>> &RotamerModifier::proximityMatricesTop()
{
    return _proximityMatricesTop;
}
RotamerLibrary &RotamerModifier::rotamerLibrary()
{
    return *_lib;
}
std::string RotamerModifier::mainChainAnchorChain() const
{
    return _instMain->currentAtoms()[0].chosenAnchor()->chain();
}
std::string RotamerModifier::secChainAnchorChain() const
{
    return _instSec->currentAtoms()[0].chosenAnchor()->chain();
}
std::map<Bouquet *, std::vector<float>> &RotamerModifier::rotModel()
{
    if (_rotModel.empty())
        _rotModel = RotamerAllowed::rotamersFromModel(*this);
    return _rotModel;
}
