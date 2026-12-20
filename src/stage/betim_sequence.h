#pragma once
#include <algorithm>
#include <stdexcept>
#include <string_view>

// Presentation only. The host owns the audio clock, the judgement, the menu
// and the saved story. No action here writes a choice or pays a show.
namespace riffstorm::stage::betim {
enum class Mode { Free, Career, Rematch };
enum class Arrival { Van, BetoOwnAmp, BetoLoan };
enum class Reply { Pending, Promise, InviteLia };
enum class Saturday { Pending, Jo, Band };
enum class Departure { Pending, HelpLoad, Radio };
enum class Result { Playing, Win, Loss, Tie };
enum class Actor { None, Player, Nina, Jo, Lia, Beto };
enum class Camera { Wide, Guitar, Right, Drums, Game, Results };
enum class Prompt { None, Reply, Start, Saturday, Departure, Results };
enum class Count { None, One, Two, Rest, Four };

struct Setup {
    Mode mode = Mode::Free;
    Arrival arrival = Arrival::Van;
    int guitar = 1;
    bool promoted = false;
    Saturday previous = Saturday::Pending; // Rematches keep the original booking.
};

struct Frame {
    std::string_view shot;
    Camera camera;
    Actor focus;
    std::string_view caption;
    Prompt prompt = Prompt::None;
    Count count = Count::None;

    std::string_view plan() const {
        switch (camera) {
        case Camera::Wide:
            return "Geral";
        case Camera::Guitar:
            return "Guitarra";
        case Camera::Right:
            return "Direita";
        case Camera::Drums:
            return "Bateria";
        case Camera::Game:
            return "Pista fixa";
        case Camera::Results:
            return "Resultado";
        }
        return {};
    }
};

class Sequence {
    enum class Part { Soundcheck, Entrance, Song, Backstage, LoadOut, Done };
    Setup setup;
    Part part;
    Reply answer = Reply::Pending;
    Saturday slot = Saturday::Pending;
    Departure exit = Departure::Pending;
    Result outcome = Result::Playing;
    Actor target = Actor::None;
    int elapsed = 0, song = 0;
    bool paused = false;

    void enter(Part next) {
        part = next;
        elapsed = 0;
    }

    int lastCut() const {
        switch (part) {
        case Part::Soundcheck:
            return 13000;
        case Part::Entrance:
            return answer == Reply::InviteLia ? 13000 : 7000;
        case Part::Backstage:
            if (slot == Saturday::Pending)
                return 0;
            return setup.mode == Mode::Career && outcome == Result::Win && slot == Saturday::Jo ? 8000 : 4000;
        case Part::LoadOut:
            return exit == Departure::Pending ? 0 : 4000;
        default:
            return 0;
        }
    }

    Frame soundcheck() const {
        if (elapsed < 3000) {
            if (setup.arrival == Arrival::Van)
                return {"BET-01", Camera::Wide, Actor::Nina,
                        "Nina monta a bateria. A gente passa o som primeiro."};
            return {"BET-01", Camera::Wide, Actor::Player,
                    borrowed() ? "A marca do bar na caixa da Jô." : "O ampli que ficou com Beto voltou."};
        }
        if (elapsed < 6000)
            return {"BET-01", Camera::Guitar, Actor::Player, instrument()};
        if (elapsed < 10000)
            return {"BET-02", Camera::Right, Actor::Jo, "Jô — O vermelho é bom. O preto dá rádio de táxi."};
        if (elapsed < 13000)
            return {"BET-02", Camera::Drums, Actor::Nina,
                    setup.promoted ? "Nina — O moleque do cartaz tá na grade."
                                   : "Nina — Um e dois. Segura o três. Igual lá em casa."};
        // Stay on Nina as she hears the player's answer. Only an invitation
        // puts Lia on stage for the extra six seconds before the call.
        return {"BET-02", Camera::Drums, Actor::Nina,
                "Jô — Domingo a Lia tá de plantão. Me dá o sábado e escuta o baixo dela.", Prompt::Reply};
    }

    Frame entrance() const {
        int t = elapsed;
        if (answer == Reply::InviteLia) {
            if (t < 4000)
                return {"BET-03", Camera::Right, Actor::Lia, "Lia puxa a frase no baixo."};
            if (t < 6000)
                return {"BET-03", Camera::Guitar, Actor::Player, instrument()};
            t -= 6000;
        }
        if (t < 3000)
            return {"BET-04", Camera::Right, Actor::Jo, "Jô — Cadê o três, Betim?"};
        if (t < 5000)
            return {"BET-04", Camera::Drums, Actor::Nina, "Nina — Deixa o desgraçado quieto!"};
        if (t < 7000)
            return {"BET-04", Camera::Wide, Actor::Jo, "Jô — Agora a tua."};
        return {"BET-04", Camera::Wide, Actor::Player, "Entrar no palco", Prompt::Start};
    }

    Frame live() const {
        if (song < 2000) {
            constexpr Count beats[] = {Count::One, Count::Two, Count::Rest, Count::Four};
            return {"BET-05", Camera::Game, Actor::Nina, {}, Prompt::None, beats[song / 500]};
        }
        if (song >= duelEnd && setup.mode != Mode::Free &&
            (outcome == Result::Win || outcome == Result::Loss))
            return {"BET-07", Camera::Right, Actor::Lia, {}};
        Actor focus = song < 16000 || song >= duelEnd ? Actor::None
                      : song < 48000                  ? Actor::Jo
                                                      : Actor::Player;
        if (target != Actor::None && ((song >= 26000 && song < 42000) || (song >= 58000 && song < 74000)))
            focus = target;
        return {"BET-06", Camera::Game, focus, {}};
    }

    Frame backstage() const {
        if (setup.mode == Mode::Rematch) {
            if (outcome == Result::Win)
                return {"BET-08", Camera::Right, Actor::Jo,
                        "Jô — Dessa vez eu entrei no três. Filha da mãe dessa pausa."};
            return {"BET-08", Camera::Drums, Actor::Nina, "Nina — A van sai às seis. Traz o caderno."};
        }
        if (outcome == Result::Loss)
            return {"BET-08", Camera::Right, Actor::Jo, "Jô — Às dez, então. Domingo eu fico pra te ver."};
        if (slot == Saturday::Pending)
            return {"BET-08", Camera::Guitar, Actor::Player,
                    answer == Reply::Promise ? "Nina ouviu a promessa. Quem toca sábado?"
                                             : "Quem toca sábado às dez?",
                    Prompt::Saturday};
        if (slot == Saturday::Jo) {
            if (elapsed < 4000)
                return {"BET-08", Camera::Right, Actor::Jo, "Jô — Lia, põe a bota. Cê toca hoje."};
            return {"BET-08", Camera::Right, Actor::Lia,
                    "Lia pega o baixo. Jô anota o telefone da banda pra Divinópolis."};
        }
        if (answer == Reply::Promise)
            return {"BET-08", Camera::Drums, Actor::Nina,
                    "Nina — Eu tava do lado, porra. Ouvi o que cê falou."};
        return {"BET-08", Camera::Right, Actor::Beto,
                "Beto — Dez em ponto. Depois do show a gente fala de Sete Lagoas."};
    }

  public:
    static constexpr int duelEnd = 80000, trackEnd = 82000;
    explicit Sequence(Setup route = {})
        : setup(route), part(route.mode == Mode::Free      ? Part::Song
                             : route.mode == Mode::Rematch ? Part::Entrance
                                                           : Part::Soundcheck) {
        if (route.mode < Mode::Free || route.mode > Mode::Rematch || route.arrival < Arrival::Van ||
            route.arrival > Arrival::BetoLoan || route.previous < Saturday::Pending ||
            route.previous > Saturday::Band || (route.guitar != 1 && route.guitar != 2) ||
            (route.mode == Mode::Rematch) != (route.previous != Saturday::Pending))
            throw std::invalid_argument("Continuidade de Betim inválida");
        slot = route.previous;
    }

    Frame frame() const {
        switch (part) {
        case Part::Soundcheck:
            return soundcheck();
        case Part::Entrance:
            return entrance();
        case Part::Song:
            return live();
        case Part::Backstage:
            return backstage();
        case Part::LoadOut:
            if (exit == Departure::Pending)
                return {"BET-08", Camera::Guitar, Actor::Player, "Ajudar com a caixa ou correr pra rádio?",
                        Prompt::Departure};
            return {"BET-08", Camera::Right, Actor::Jo,
                    exit == Departure::HelpLoad ? "Jô — Pega a outra alça. A bancada tá liberada."
                                                : "A caixa fica no chão. Jô ainda espera uma mão."};
        case Part::Done:
            break;
        }
        return {{}, Camera::Results, Actor::None, {}, Prompt::Results};
    }

    std::string_view instrument() const {
        return setup.guitar == 2 ? "Guitarra 02 · Captador duplo" : "Guitarra 01 · Seis cordas usadas";
    }
    const Setup &route() const { return setup; }
    Reply reply() const { return answer; }
    bool borrowed() const { return setup.mode == Mode::Career && setup.arrival == Arrival::BetoLoan; }
    Saturday saturday() const { return slot; }
    Departure departure() const { return exit; }
    int songMs() const { return song; }
    int sceneMs() const { return elapsed; }
    bool playing() const { return part == Part::Song; }
    void pause(bool value) { paused = value; }

    // Each dramatic block uses local time. A large frame or skip may stop at a
    // question, but never chooses a reply or starts the audio on the host's behalf.
    bool scene(int deltaMs) {
        if (paused || deltaMs < 0 || elapsed >= lastCut())
            return false;
        elapsed += std::min(deltaMs, lastCut() - elapsed);
        if (elapsed == lastCut()) {
            if (part == Part::Backstage)
                enter(borrowed() ? Part::LoadOut : Part::Done);
            else if (part == Part::LoadOut)
                enter(Part::Done);
        }
        return true;
    }
    bool skip() { return scene(lastCut() - elapsed); }

    bool choose(Reply choice) {
        if (paused || frame().prompt != Prompt::Reply ||
            (choice != Reply::Promise && choice != Reply::InviteLia))
            return false;
        answer = choice;
        enter(Part::Entrance);
        return true;
    }

    bool start() {
        if (paused || frame().prompt != Prompt::Start)
            return false;
        enter(Part::Song);
        return true;
    }

    // Absolute calibrated audio time, never wall time. Pass the actual target
    // from the duel after resolving a return. An early result means elimination.
    bool track(int songMs, Result result = Result::Playing, Actor actualTarget = Actor::None) {
        if (paused || part != Part::Song || songMs < song || result < Result::Playing ||
            result > Result::Tie ||
            (actualTarget != Actor::None && actualTarget != Actor::Player && actualTarget != Actor::Jo) ||
            (outcome != Result::Playing && result != Result::Playing && outcome != result))
            return false;
        song = std::min(songMs, trackEnd);
        if (result != Result::Playing)
            outcome = result;
        target = actualTarget;
        if (outcome == Result::Playing) {
            if (song == trackEnd && setup.mode == Mode::Free)
                enter(Part::Done);
            return true;
        }
        if (song < duelEnd) {
            enter(Part::Done);
        } else if (song == trackEnd) {
            if (setup.mode == Mode::Free || outcome == Result::Tie) {
                enter(Part::Done);
            } else {
                if (outcome == Result::Loss && setup.mode == Mode::Career)
                    slot = Saturday::Jo;
                enter(Part::Backstage);
            }
        }
        return true;
    }

    bool choose(Saturday choice) {
        if (paused || frame().prompt != Prompt::Saturday ||
            (choice != Saturday::Jo && choice != Saturday::Band))
            return false;
        slot = choice;
        return true;
    }

    bool choose(Departure choice) {
        if (paused || frame().prompt != Prompt::Departure ||
            (choice != Departure::HelpLoad && choice != Departure::Radio))
            return false;
        exit = choice;
        return true;
    }
};
} // namespace riffstorm::stage::betim
